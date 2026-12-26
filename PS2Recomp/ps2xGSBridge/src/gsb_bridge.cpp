// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team, PS2Recomp contributors
// SPDX-License-Identifier: GPL-3.0+
//
// Stands in for pcsx2/GS/GS.cpp: opens one GS device and renderer and feeds it the
// game's GIF traffic. Parts are taken from GS.cpp (open/close, transfers, vsync,
// wrapped memory, alpha min/max).

#include "ps2x_gsbridge.h"
#include "gsb_cuts.h"
#include "gsb_shared.h"

#include "Config.h"
#include "GS/GS.h"
#include "GS/GSPerfMon.h"
#include "GS/GSUtil.h"
#include "GS/MultiISA.h"
#include "GS/Renderers/Common/GSDevice.h"
#include "GS/Renderers/Common/GSRenderer.h"
#include "GS/Renderers/HW/GSRendererHW.h"
#include "GS/Renderers/HW/GSTextureReplacements.h"
#include "GS/Renderers/Null/GSRendererNull.h"
#include "GS/Renderers/SW/GSRendererSW.h"
#include "GS/Renderers/Vulkan/GSDeviceVK.h"
#include "GS/Renderers/DX11/GSDevice11.h"
#include "GS/Renderers/DX12/GSDevice12.h"

#include "common/Console.h"
#include "common/FileSystem.h"
#include "common/Path.h"
#include "common/RedtapeWindows.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

Pcsx2Config::GSOptions GSConfig;

static GSRendererType GSCurrentRenderer = GSRendererType::VK;

GSRendererType GSGetCurrentRenderer()
{
	return GSCurrentRenderer;
}

bool GSIsHardwareRenderer()
{
	return (GSCurrentRenderer != GSRendererType::SW);
}

std::string GetDefaultAdapter()
{
	return "(Default)";
}

u32 GSGetMaxUpscaleMultiplier(u32 max_texture_size)
{
	// Same rule as GS.cpp: 4096 or whatever the device allows / 1024.
	return std::max(max_texture_size / 1024u, 1u);
}

void GSResetStats()
{
	g_perfmon.Reset();
}

std::pair<u8, u8> GSGetRGBA8AlphaMinMax(const void* data, u32 width, u32 height, u32 stride)
{
	// Scalar version of GS.cpp's; only used for texture replacements and uploads.
	u8 mn = 0xFF, mx = 0;
	const u8* row = static_cast<const u8*>(data);
	for (u32 y = 0; y < height; y++, row += stride)
	{
		for (u32 x = 0; x < width; x++)
		{
			const u8 a = row[x * 4 + 3];
			mn = std::min(mn, a);
			mx = std::max(mx, a);
		}
	}
	return {mn, mx};
}

static HANDLE s_fh = NULL;

void* GSAllocateWrappedMemory(size_t size, size_t repeat)
{
	pxAssertRel(!s_fh, "Has no file mapping");

	s_fh = CreateFileMapping(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, static_cast<DWORD>(size), nullptr);
	if (s_fh == NULL)
		return nullptr;

	u8* base = static_cast<u8*>(VirtualAlloc2(GetCurrentProcess(), nullptr, repeat * size,
		MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0));
	if (base)
	{
		bool okay = true;
		for (size_t i = 0; i < repeat; i++)
		{
			u8* addr = base + i * size;
			if ((i != (repeat - 1) && !VirtualFreeEx(GetCurrentProcess(), addr, size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER)) ||
				!MapViewOfFile3(s_fh, GetCurrentProcess(), addr, 0, size, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0))
			{
				okay = false;
				for (size_t j = 0; j < i; j++)
					UnmapViewOfFile2(GetCurrentProcess(), base + j * size, MEM_PRESERVE_PLACEHOLDER);
				break;
			}
		}
		if (okay)
			return base;
		VirtualFreeEx(GetCurrentProcess(), base, 0, MEM_RELEASE);
	}

	CloseHandle(s_fh);
	s_fh = NULL;
	return nullptr;
}

void GSFreeWrappedMemory(void* ptr, size_t size, size_t repeat)
{
	for (size_t i = 0; i < repeat; i++)
		UnmapViewOfFile2(GetCurrentProcess(), static_cast<u8*>(ptr) + i * size, MEM_PRESERVE_PLACEHOLDER);
	VirtualFreeEx(GetCurrentProcess(), ptr, 0, MEM_RELEASE);
	if (s_fh)
		CloseHandle(s_fh);
	s_fh = NULL;
}

namespace ps2x_gsbridge
{
	// One lock for everything: the GS and the Vulkan device are single-threaded.
	static std::recursive_mutex s_lock;
	static std::string s_error;
	static std::unique_ptr<GSDownloadTexture> s_download;
	alignas(64) static u8 s_privRegs[0x2000];

	// The picture kept at the last VSync for the runtime's window.
	static std::mutex s_frameLock;
	static std::vector<u8> s_frame;
	static u32 s_frameWidth = 0;
	static u32 s_frameHeight = 0;
	static u64 s_frameSerial = 0;

	// See SetOutput.
	static float s_scale = 1.0f;
	static u32 s_halvings = 0;
	static u32 s_showHeight = 0;

	// For the paths whose commands can come in pieces (2 and 3); path 1 always has whole ones.
	static gsb::Cuts s_cuts[2];
	// The last packet of each, for the log.
	struct Seen
	{
		uint64_t number, first, second;
		uint32_t qwc;
	};
	static Seen s_last[2];
	static uint64_t s_packets, s_startedOver;

	static void CloseAll()
	{
		for (gsb::Cuts& cuts : s_cuts)
			cuts.reset();
		s_download.reset();
		SharedFramesDestroy();
		if (g_gs_renderer)
		{
			g_gs_renderer->Destroy();
			g_gs_renderer.reset();
		}
		if (g_gs_device)
		{
			g_gs_device->Destroy();
			g_gs_device.reset();
		}
	}

	const char* RendererName(Renderer renderer)
	{
		switch (renderer)
		{
			case Renderer::D3D11: return "Direct3D 11";
			case Renderer::D3D12: return "Direct3D 12";
			case Renderer::Software: return "Software";
			default: return "Vulkan";
		}
	}

	// How many extra threads the software renderer draws with. Eight are hardly faster than four.
	static int SoftwareThreads()
	{
		if (const char* wanted = std::getenv("PS2X_SW_THREADS"); wanted && *wanted)
			return std::clamp(std::atoi(wanted), 0, 16);
		return std::clamp(static_cast<int>(std::thread::hardware_concurrency()) / 2 - 2, 2, 4);
	}

	// What the open renderer and its graphics card can do of s_scale.
	static float UsableScale()
	{
		if (!GSIsHardwareRenderer())
			return 1.0f;
		return std::clamp(s_scale, 1.0f, static_cast<float>(GSGetMaxUpscaleMultiplier(g_gs_device->GetMaxTextureSize())));
	}

	void SetOutput(float scale, uint32_t halvings, uint32_t showHeight)
	{
		std::lock_guard lock(s_lock);
		s_halvings = halvings;
		s_showHeight = showHeight;
		s_scale = scale;
		if (!g_gs_renderer || UsableScale() == GSConfig.UpscaleMultiplier)
			return;
		// What is drawn so far goes back into the PS2's memory; everything after it is drawn in the new size.
		g_gs_renderer->Flush(GSState::GSFlushReason::GSREOPEN);
		g_gs_renderer->ReadbackTextureCache();
		g_gs_renderer->PurgeTextureCache(true, true, true);
		GSConfig.UpscaleMultiplier = UsableScale();
		g_gs_renderer->UpdateRenderFixes();
		g_gs_device->ClearCurrent();
		g_gs_device->PurgePool();
		s_download.reset();
		SharedFramesCreate(GSConfig.UpscaleMultiplier);
		std::fprintf(stderr, "[gs] drawing %.2f times as big\n", GSConfig.UpscaleMultiplier);
	}

	bool Open(Renderer renderer, std::string* error)
	{
		std::lock_guard lock(s_lock);
		CloseAll();
		s_error.clear();
		std::memset(s_privRegs, 0, sizeof(s_privRegs));

		// Shaders ship in the exe (packed_files.cpp says where they are then) or in resources/ next to it; compiled
		// ones are cached in gs_cache/.
		const std::string exeDir(Path::GetDirectory(FileSystem::GetProgramPath()));
		const char* const packed = std::getenv("PS2X_GS_RESOURCES");
		EmuFolders::Resources = packed && *packed ? std::string(packed) : Path::Combine(exeDir, "resources");
		EmuFolders::Cache = Path::Combine(exeDir, "gs_cache");
		EmuFolders::Textures = Path::Combine(exeDir, "gs_textures");
		FileSystem::EnsureDirectoryExists(EmuFolders::Cache.c_str(), false);

		const GSRendererType type = renderer == Renderer::D3D11 ? GSRendererType::DX11
		                            : renderer == Renderer::D3D12 ? GSRendererType::DX12
		                            : renderer == Renderer::Software ? GSRendererType::SW
		                                                             : GSRendererType::VK;
		GSConfig = Pcsx2Config::GSOptions();
		GSConfig.Renderer = type;
		GSConfig.UpscaleMultiplier = 1.0f;
		GSConfig.SWExtraThreads = SoftwareThreads();
		GSCurrentRenderer = type;

		switch (renderer)
		{
			case Renderer::Software: // PCSX2 joins the two display circuits on the graphics card
			case Renderer::D3D11:
				g_gs_device = std::make_unique<GSDevice11>();
				break;
			case Renderer::D3D12:
				g_gs_device = std::make_unique<GSDevice12>();
				break;
			case Renderer::Vulkan:
			default:
				g_gs_device = std::make_unique<GSDeviceVK>();
				break;
		}

		bool created = g_gs_device->Create(GSVSyncMode::Disabled, false);
		if (!created && renderer == Renderer::Software)
		{
			g_gs_device->Destroy();
			g_gs_device = std::make_unique<GSDeviceVK>();
			created = g_gs_device->Create(GSVSyncMode::Disabled, false);
		}
		if (!created)
		{
			if (s_error.empty())
				s_error = std::string("Could not start ") + RendererName(renderer) + " on this graphics card.";
			g_gs_device->Destroy();
			g_gs_device.reset();
			if (error)
				*error = s_error;
			return false;
		}
		std::fprintf(stderr, "[gs-%s] %s\n", RendererName(renderer), g_gs_device->GetDriverInfo().c_str());
		GSConfig.UpscaleMultiplier = UsableScale();
		if (GSConfig.UpscaleMultiplier != 1.0f)
			std::fprintf(stderr, "[gs] drawing %.2f times as big\n", GSConfig.UpscaleMultiplier);

		GSVertexSW::InitStatic();
		if (renderer == Renderer::Software)
		{
			g_gs_renderer = std::unique_ptr<GSRenderer>(MULTI_ISA_SELECT(makeGSRendererSW)(GSConfig.SWExtraThreads));
			std::fprintf(stderr, "[gs-Software] drawing with %d threads\n", static_cast<int>(GSConfig.SWExtraThreads));
		}
		else
			g_gs_renderer = std::make_unique<GSRendererHW>();
		g_gs_renderer->SetRegsMem(s_privRegs);
		g_gs_renderer->ResetPCRTC();
		g_gs_renderer->UpdateRenderFixes();
		g_perfmon.Reset();
		SharedFramesCreate(GSConfig.UpscaleMultiplier);
		return true;
	}

	void Close()
	{
		std::lock_guard lock(s_lock);
		CloseAll();
	}

	bool IsOpen()
	{
		std::lock_guard lock(s_lock);
		return static_cast<bool>(g_gs_renderer);
	}

	void Transfer(int path, const uint8_t* data, uint32_t sizeBytes)
	{
		std::lock_guard lock(s_lock);
		if (!g_gs_renderer || !data || sizeBytes < 16)
			return;
		u8* mem = const_cast<u8*>(data);
		const u32 qwc = sizeBytes / 16;
		++s_packets;
		if (path == 1)
			g_gs_renderer->Transfer<0>(mem, qwc);
		else if (path == 4)
			g_gs_renderer->Transfer<3>(mem, qwc);
		else
		{
			const int which = path == 2 ? 0 : 1;
			gsb::Cuts& cuts = s_cuts[which];
			Seen& last = s_last[which];
			const uint32_t open = cuts.left();
			if (cuts.startsOver(mem, qwc))
			{
				g_gs_renderer->SoftReset(path == 2 ? 2 : 4);
				if (s_startedOver++ < 10)
					std::fprintf(stderr, "[gs] path %d: packet %llu (%u quadwords, starts %016llx %016llx) lacked %u quadwords; dropped its rest at packet %llu (%u quadwords)\n", path,
						static_cast<unsigned long long>(last.number), last.qwc, static_cast<unsigned long long>(last.first),
						static_cast<unsigned long long>(last.second), open, static_cast<unsigned long long>(s_packets), qwc);
			}
			const gsb::Cuts::Piece piece = cuts.next(mem, qwc);
			std::memcpy(&last.first, mem, 16);
			last.number = s_packets, last.qwc = qwc;
			if (piece.qwc != 0 && path == 2)
				g_gs_renderer->Transfer<1>(const_cast<u8*>(piece.data), piece.qwc);
			else if (piece.qwc != 0)
				g_gs_renderer->Transfer<2>(const_cast<u8*>(piece.data), piece.qwc);
		}
	}

	std::atomic<uint64_t> s_fifoReads{0}, s_fifoReadNs{0}, s_readBacks{0}, s_readBackNs{0};

	void ReadFIFO(uint8_t* dst, uint32_t sizeQwords)
	{
		std::lock_guard lock(s_lock);
		if (!g_gs_renderer)
			return;
		const auto start = std::chrono::steady_clock::now();
		g_gs_renderer->InitReadFIFO(dst, sizeQwords);
		g_gs_renderer->ReadFIFO(dst, sizeQwords);
		s_fifoReads.fetch_add(1, std::memory_order_relaxed);
		s_fifoReadNs.fetch_add(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
			std::chrono::steady_clock::now() - start).count()), std::memory_order_relaxed);
	}

	Stats GetStats()
	{
		Stats stats;
		stats.framesShared = g_statShared.load(std::memory_order_relaxed);
		stats.framesDropped = g_statDropped.load(std::memory_order_relaxed);
		stats.framesReadBack = s_readBacks.load(std::memory_order_relaxed);
		stats.gpuWaitNs = g_statGpuWaitNs.load(std::memory_order_relaxed) + s_readBackNs.load(std::memory_order_relaxed);
		stats.fifoReads = s_fifoReads.load(std::memory_order_relaxed);
		stats.fifoReadNs = s_fifoReadNs.load(std::memory_order_relaxed);
		return stats;
	}

	void SaveLocalMemory(uint8_t* dst, uint32_t sizeBytes)
	{
		std::lock_guard lock(s_lock);
		if (!g_gs_renderer || !dst)
			return;
		// Render targets live on the graphics card until they are read back.
		g_gs_renderer->Flush(GSState::GSFlushReason::GSREOPEN);
		g_gs_renderer->ReadbackTextureCache();
		if (!GSIsHardwareRenderer())
		{
			// The software renderer's threads may still be drawing: a read of the whole memory
			// (1024x1024 pixels of 32 bits) makes it wait for them.
			GIFRegBITBLTBUF all = {};
			all.SBW = 16;
			all.SPSM = PSMCT32;
			g_gs_renderer->InvalidateLocalMem(all, GSVector4i(0, 0, 1024, 1024));
		}
		std::memcpy(dst, g_gs_renderer->m_mem.vm8(), std::min<size_t>(sizeBytes, GSLocalMemory::m_vmsize));
	}

	void LoadLocalMemory(const uint8_t* src, uint32_t sizeBytes)
	{
		std::lock_guard lock(s_lock);
		if (!g_gs_renderer || !src)
			return;
		g_gs_renderer->Flush(GSState::GSFlushReason::GSREOPEN);
		std::memcpy(g_gs_renderer->m_mem.vm8(), src, std::min<size_t>(sizeBytes, GSLocalMemory::m_vmsize));
		// Anything cached on the graphics card is now stale.
		g_gs_renderer->PurgeTextureCache(true, true, true);
	}

	// Copies the picture the GS shows into s_frame (GPU readback, waits for the GPU).
	static void KeepFrame(GSTexture* const current)
	{
		if (SharedFramesPublish(current))
			return;

		const u32 w = static_cast<u32>(current->GetWidth());
		const u32 h = static_cast<u32>(current->GetHeight());
		if (!s_download || s_download->GetWidth() != w || s_download->GetHeight() != h)
		{
			s_download.reset();
			s_download = g_gs_device->CreateDownloadTexture(w, h, GSTexture::Format::Color);
			if (!s_download)
				return;
		}

		const GSVector4i rc(0, 0, static_cast<int>(w), static_cast<int>(h));
		const auto start = std::chrono::steady_clock::now();
		s_download->CopyFromTexture(rc, current, rc, 0, true);
		s_download->Flush();
		s_readBacks.fetch_add(1, std::memory_order_relaxed);
		s_readBackNs.fetch_add(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
			std::chrono::steady_clock::now() - start).count()), std::memory_order_relaxed);
		if (!s_download->Map(rc))
			return;

		{
			std::lock_guard frameLock(s_frameLock);
			s_frame.resize(static_cast<size_t>(w) * h * 4);
			const u8* src = s_download->GetMapPointer();
			const u32 pitch = s_download->GetMapPitch();
			for (u32 y = 0; y < h; y++)
			{
				u8* row = &s_frame[static_cast<size_t>(y) * w * 4];
				std::memcpy(row, src + static_cast<size_t>(y) * pitch, static_cast<size_t>(w) * 4);
				// The window draws with blending; the TV shows the picture solid (as the CPU renderer does).
				for (u32 x = 0; x < w; x++)
					row[x * 4 + 3] = 0xFF;
			}
			s_frameWidth = w;
			s_frameHeight = h;
			++s_frameSerial;
		}
		s_download->Unmap();
	}

	static void KeepCurrentFrame()
	{
		GSTexture* shown = g_gs_device->GetCurrent();
		if (!shown)
			return;
		// Half as wide and high, with the middle of every four pixels: SSAA, and less to copy when the window is small.
		constexpr u32 kSmallest = 448;
		GSTexture* made = nullptr;
		if (GSConfig.UpscaleMultiplier > 1.0f)
		{
			for (u32 n = 0;; n++)
			{
				const int w = shown->GetWidth() / 2, h = shown->GetHeight() / 2;
				if (w < 1 || h < 1 || (n >= s_halvings && (s_showHeight == 0 || static_cast<u32>(h) < std::max(s_showHeight, kSmallest))))
					break;
				GSTexture* const half = g_gs_device->CreateRenderTarget(w, h, GSTexture::Format::Color, false);
				if (!half)
					break;
				g_gs_device->StretchRect(shown, half, ShaderConvert::COPY, Filter::Biln);
				if (made)
					g_gs_device->Recycle(made);
				shown = made = half;
			}
		}
		KeepFrame(shown);
		if (made)
			g_gs_device->Recycle(made);
	}

	void VSync(const uint64_t displayRegs[kDisplayRegCount], uint32_t field, bool keepFrame)
	{
		std::lock_guard lock(s_lock);
		if (!g_gs_renderer)
			return;

		for (int i = 0; i < kDisplayRegCount; i++)
			std::memcpy(s_privRegs + i * 0x10, &displayRegs[i], sizeof(u64));
		// CSR.FIELD tells the GS which field of an interlaced frame is shown.
		GSRenderer& r = *g_gs_renderer;
		r.m_regs->CSR.rFIELD = field & 1;

		// From GSvsync() in GS.cpp.
		r.PCRTCDisplays.SetVideoMode(r.GetVideoMode());
		r.PCRTCDisplays.EnableDisplays(r.m_regs->PMODE, r.m_regs->SMODE2, r.isReallyInterlaced());
		r.PCRTCDisplays.SetRects(0, r.m_regs->DISP[0].DISPLAY, r.m_regs->DISP[0].DISPFB);
		r.PCRTCDisplays.SetRects(1, r.m_regs->DISP[1].DISPLAY, r.m_regs->DISP[1].DISPFB);
		r.PCRTCDisplays.CheckSameSource();
		r.PCRTCDisplays.CalculateDisplayOffset(r.m_scanmask_used);
		r.PCRTCDisplays.CalculateFramebufferOffset(r.m_scanmask_used, r.m_regs->DISP[0].DISPFB, r.m_regs->DISP[1].DISPFB);
		r.Flush(GSState::VSYNC);
		r.VSync(field & 1, true, r.IsIdleFrame());

		if (keepFrame)
			KeepCurrentFrame();
	}

	bool TakeFrame(std::vector<uint8_t>& rgba, uint32_t& width, uint32_t& height, uint64_t& serial)
	{
		std::lock_guard frameLock(s_frameLock);
		if (s_frameSerial == 0)
			return false;
		if (serial != s_frameSerial)
			rgba.swap(s_frame);
		width = s_frameWidth;
		height = s_frameHeight;
		serial = s_frameSerial;
		return true;
	}

	void SetLastError(std::string message)
	{
		s_error = std::move(message);
	}

	const char* LastError()
	{
		return s_error.c_str();
	}
}
