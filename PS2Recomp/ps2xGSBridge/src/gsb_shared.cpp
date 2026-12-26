// SPDX-License-Identifier: GPL-3.0+
// Shares finished frames with the window's OpenGL context through exported Vulkan memory,
// so the picture stays on the graphics card and the GS never waits for it to be read back.
//
// Each of kSharedSlots images goes round:  Free -> (GS thread copies the frame in, signals
// "ready") -> Published -> (window waits "ready", copies it, signals "release") -> Free.
// The GS thread only reuses a slot after the window has released it, and only waits on a
// "release" signal the window has already submitted, so neither side can hang the other.

#include "ps2x_gsbridge.h"
#include "gsb_shared.h"

#include "GS/Renderers/Vulkan/GSDeviceVK.h"
#include "GS/Renderers/Vulkan/GSTextureVK.h"

#include "common/Console.h"
#include "common/RedtapeWindows.h"

#include <algorithm>
#include <cstdio>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <vector>

extern bool g_ps2x_vk_external_win32;

namespace ps2x_gsbridge
{
	std::atomic<uint64_t> g_statShared{0}, g_statDropped{0}, g_statGpuWaitNs{0};

	namespace
	{
		u32 s_slotWidth = 1024, s_slotHeight = 1024; // largest frame shared; PS2 output is at most 640x512 here, times the scale

		enum class SlotState
		{
			Free,
			InUse, // the GS thread is filling it
			Published,
		};

		struct Slot
		{
			VkImage image = VK_NULL_HANDLE;
			VkDeviceMemory memory = VK_NULL_HANDLE;
			VkDeviceSize memorySize = 0;
			VkSemaphore ready = VK_NULL_HANDLE;
			VkSemaphore release = VK_NULL_HANDLE;
			VkCommandBuffer cmd = VK_NULL_HANDLE;
			VkFence fence = VK_NULL_HANDLE;
			bool submittedOnce = false;
			bool waitRelease = false; // the window has signalled "release" since our last use
			SlotState state = SlotState::Free;
		};

		std::mutex s_sharedLock; // guards slot states, s_published and the handles below
		Slot s_slots[kSharedSlots];
		VkCommandPool s_pool = VK_NULL_HANDLE;
		bool s_created = false;
		u32 s_next = 0;
		uint64_t s_generation = 0;
		std::vector<SharedFrame> s_published;
		std::atomic<bool> s_disabled{false};
		SharedSlotInfo s_info[kSharedSlots] = {};
		bool s_handlesTaken = true;

		PFN_vkGetMemoryWin32HandleKHR s_getMemoryHandle = nullptr;
		PFN_vkGetSemaphoreWin32HandleKHR s_getSemaphoreHandle = nullptr;

		// The open device when it is a Vulkan one. GSDeviceVK::GetInstance() casts whatever device is
		// open, which after a Direct3D renderer took over would be the wrong type.
		GSDeviceVK* OpenVulkanDevice()
		{
			return (g_gs_device && g_gs_device->GetRenderAPI() == RenderAPI::Vulkan) ? GSDeviceVK::GetInstance() : nullptr;
		}

		u32 FindDeviceLocalMemory(VkPhysicalDevice physical, u32 typeBits)
		{
			VkPhysicalDeviceMemoryProperties props;
			vkGetPhysicalDeviceMemoryProperties(physical, &props);
			for (u32 i = 0; i < props.memoryTypeCount; i++)
			{
				if ((typeBits & (1u << i)) && (props.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
					return i;
			}
			for (u32 i = 0; i < props.memoryTypeCount; i++)
			{
				if (typeBits & (1u << i))
					return i;
			}
			return UINT32_MAX;
		}

		VkSemaphore CreateExportedSemaphore(VkDevice device)
		{
			VkExportSemaphoreCreateInfo exportInfo = {VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO};
			exportInfo.handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_WIN32_BIT;
			VkSemaphoreCreateInfo info = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, &exportInfo};
			VkSemaphore sem = VK_NULL_HANDLE;
			return vkCreateSemaphore(device, &info, nullptr, &sem) == VK_SUCCESS ? sem : VK_NULL_HANDLE;
		}

		void* ExportSemaphore(VkDevice device, VkSemaphore sem)
		{
			VkSemaphoreGetWin32HandleInfoKHR info = {VK_STRUCTURE_TYPE_SEMAPHORE_GET_WIN32_HANDLE_INFO_KHR};
			info.semaphore = sem;
			info.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_WIN32_BIT;
			HANDLE handle = nullptr;
			return s_getSemaphoreHandle(device, &info, &handle) == VK_SUCCESS ? handle : nullptr;
		}

		bool CreateSlot(GSDeviceVK* dev, Slot& slot, SharedSlotInfo& info)
		{
			const VkDevice device = dev->GetDevice();

			VkExternalMemoryImageCreateInfo externalInfo = {VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO};
			externalInfo.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_WIN32_BIT;
			VkImageCreateInfo imageInfo = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, &externalInfo};
			imageInfo.imageType = VK_IMAGE_TYPE_2D;
			imageInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
			imageInfo.extent = {s_slotWidth, s_slotHeight, 1};
			imageInfo.mipLevels = 1;
			imageInfo.arrayLayers = 1;
			imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
			imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
			imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
			imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			if (vkCreateImage(device, &imageInfo, nullptr, &slot.image) != VK_SUCCESS)
				return false;

			VkMemoryRequirements req;
			vkGetImageMemoryRequirements(device, slot.image, &req);
			VkMemoryDedicatedAllocateInfo dedicated = {VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO};
			dedicated.image = slot.image;
			VkExportMemoryAllocateInfo exportInfo = {VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, &dedicated};
			exportInfo.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_WIN32_BIT;
			VkMemoryAllocateInfo alloc = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &exportInfo};
			alloc.allocationSize = req.size;
			alloc.memoryTypeIndex = FindDeviceLocalMemory(dev->GetPhysicalDevice(), req.memoryTypeBits);
			if (alloc.memoryTypeIndex == UINT32_MAX || vkAllocateMemory(device, &alloc, nullptr, &slot.memory) != VK_SUCCESS)
				return false;
			if (vkBindImageMemory(device, slot.image, slot.memory, 0) != VK_SUCCESS)
				return false;
			slot.memorySize = req.size;

			slot.ready = CreateExportedSemaphore(device);
			slot.release = CreateExportedSemaphore(device);
			if (!slot.ready || !slot.release)
				return false;

			VkCommandBufferAllocateInfo cmdInfo = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
			cmdInfo.commandPool = s_pool;
			cmdInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			cmdInfo.commandBufferCount = 1;
			if (vkAllocateCommandBuffers(device, &cmdInfo, &slot.cmd) != VK_SUCCESS)
				return false;
			VkFenceCreateInfo fenceInfo = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
			fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
			if (vkCreateFence(device, &fenceInfo, nullptr, &slot.fence) != VK_SUCCESS)
				return false;

			VkMemoryGetWin32HandleInfoKHR memHandleInfo = {VK_STRUCTURE_TYPE_MEMORY_GET_WIN32_HANDLE_INFO_KHR};
			memHandleInfo.memory = slot.memory;
			memHandleInfo.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_WIN32_BIT;
			HANDLE memHandle = nullptr;
			if (s_getMemoryHandle(device, &memHandleInfo, &memHandle) != VK_SUCCESS)
				return false;
			info.memoryHandle = memHandle;
			info.memorySize = slot.memorySize;
			info.readySemaphore = ExportSemaphore(device, slot.ready);
			info.releaseSemaphore = ExportSemaphore(device, slot.release);
			info.width = s_slotWidth;
			info.height = s_slotHeight;
			return info.readySemaphore && info.releaseSemaphore;
		}

		void CloseInfoHandles()
		{
			for (SharedSlotInfo& info : s_info)
			{
				for (void* h : {info.memoryHandle, info.readySemaphore, info.releaseSemaphore})
				{
					if (h)
						CloseHandle(static_cast<HANDLE>(h));
				}
				info = {};
			}
		}
	}

	void SharedFramesCreate(float scale)
	{
		SharedFramesDestroy();
		s_slotWidth = std::max(1024u, static_cast<u32>(720.0f * scale));
		s_slotHeight = std::max(1024u, static_cast<u32>(576.0f * scale));
		GSDeviceVK* dev = OpenVulkanDevice();
		if (!dev || !g_ps2x_vk_external_win32)
			return;
		if (const char* env = std::getenv("PS2X_VK_SHARED"); env && env[0] == '0')
			return;

		const VkDevice device = dev->GetDevice();
		s_getMemoryHandle = reinterpret_cast<PFN_vkGetMemoryWin32HandleKHR>(vkGetDeviceProcAddr(device, "vkGetMemoryWin32HandleKHR"));
		s_getSemaphoreHandle = reinterpret_cast<PFN_vkGetSemaphoreWin32HandleKHR>(vkGetDeviceProcAddr(device, "vkGetSemaphoreWin32HandleKHR"));
		if (!s_getMemoryHandle || !s_getSemaphoreHandle)
			return;

		VkCommandPoolCreateInfo poolInfo = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
		poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		poolInfo.queueFamilyIndex = dev->GetGraphicsQueueFamilyIndex();
		if (vkCreateCommandPool(device, &poolInfo, nullptr, &s_pool) != VK_SUCCESS)
			return;

		std::lock_guard lock(s_sharedLock);
		s_created = true; // so a failure below is cleaned up by SharedFramesDestroy
		s_handlesTaken = false;
		for (u32 i = 0; i < kSharedSlots; i++)
		{
			if (!CreateSlot(dev, s_slots[i], s_info[i]))
			{
				Console.Warning("[gs-vulkan] frames cannot be shared with the window; reading them back instead");
				s_sharedLock.unlock();
				SharedFramesDestroy();
				s_sharedLock.lock();
				return;
			}
		}
		s_next = 0;
		s_published.clear();
		s_disabled.store(false);
		s_handlesTaken = false;
		++s_generation;
	}

	void SharedFramesDestroy()
	{
		GSDeviceVK* dev = OpenVulkanDevice();
		std::lock_guard lock(s_sharedLock);
		if (!s_created && s_pool == VK_NULL_HANDLE)
			return;
		const VkDevice device = dev ? dev->GetDevice() : VK_NULL_HANDLE;
		if (device)
		{
			vkDeviceWaitIdle(device);
			for (Slot& slot : s_slots)
			{
				if (slot.fence)
					vkDestroyFence(device, slot.fence, nullptr);
				if (slot.ready)
					vkDestroySemaphore(device, slot.ready, nullptr);
				if (slot.release)
					vkDestroySemaphore(device, slot.release, nullptr);
				if (slot.image)
					vkDestroyImage(device, slot.image, nullptr);
				if (slot.memory)
					vkFreeMemory(device, slot.memory, nullptr);
				slot = {};
			}
			if (s_pool)
				vkDestroyCommandPool(device, s_pool, nullptr);
		}
		s_pool = VK_NULL_HANDLE;
		if (!s_handlesTaken)
			CloseInfoHandles();
		s_handlesTaken = true;
		s_published.clear();
		s_created = false;
		++s_generation;
	}

	bool SharedFramesPublish(GSTexture* current)
	{
		GSDeviceVK* dev = OpenVulkanDevice();
		if (!dev || !current || s_disabled.load(std::memory_order_acquire))
			return false;

		Slot* slot = nullptr;
		u32 index = 0;
		bool waitRelease = false;
		{
			std::lock_guard lock(s_sharedLock);
			if (!s_created)
				return false;
			for (u32 n = 0; n < kSharedSlots; n++)
			{
				const u32 i = (s_next + n) % kSharedSlots;
				if (s_slots[i].state == SlotState::Free)
				{
					slot = &s_slots[i];
					index = i;
					break;
				}
			}
			if (!slot)
			{
				g_statDropped.fetch_add(1, std::memory_order_relaxed);
				return true; // the window is behind: drop this frame
			}
			slot->state = SlotState::InUse;
			waitRelease = slot->waitRelease;
			slot->waitRelease = false;
			s_next = (index + 1) % kSharedSlots;
		}

		const VkDevice device = dev->GetDevice();
		const auto waitStart = std::chrono::steady_clock::now();
		vkWaitForFences(device, 1, &slot->fence, VK_TRUE, UINT64_MAX); // long done in practice
		g_statGpuWaitNs.fetch_add(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
			std::chrono::steady_clock::now() - waitStart).count()), std::memory_order_relaxed);
		vkResetFences(device, 1, &slot->fence);

		// Finish what the GS recorded, leaving the frame ready to copy from.
		GSTextureVK* const src = static_cast<GSTextureVK*>(current);
		src->TransitionToLayout(GSTextureVK::Layout::CopySrc);
		dev->SubmitRecordedWork();

		const u32 w = std::min<u32>(static_cast<u32>(current->GetWidth()), s_slotWidth);
		const u32 h = std::min<u32>(static_cast<u32>(current->GetHeight()), s_slotHeight);
		const u32 family = dev->GetGraphicsQueueFamilyIndex();

		vkResetCommandBuffer(slot->cmd, 0);
		VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
		begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		vkBeginCommandBuffer(slot->cmd, &begin);

		VkImageMemoryBarrier toDst = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
		toDst.srcAccessMask = 0;
		toDst.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		toDst.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; // the old contents are not needed
		toDst.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		toDst.srcQueueFamilyIndex = slot->submittedOnce ? VK_QUEUE_FAMILY_EXTERNAL : VK_QUEUE_FAMILY_IGNORED;
		toDst.dstQueueFamilyIndex = slot->submittedOnce ? family : VK_QUEUE_FAMILY_IGNORED;
		toDst.image = slot->image;
		toDst.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
		vkCmdPipelineBarrier(slot->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
			0, nullptr, 0, nullptr, 1, &toDst);

		VkImageBlit blit = {};
		blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
		blit.srcOffsets[1] = {static_cast<int32_t>(w), static_cast<int32_t>(h), 1};
		blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
		blit.dstOffsets[1] = {static_cast<int32_t>(w), static_cast<int32_t>(h), 1};
		vkCmdBlitImage(slot->cmd, src->GetImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, slot->image,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);

		// Hand the image to OpenGL, ready to be read.
		VkImageMemoryBarrier toGl = toDst;
		toGl.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		toGl.dstAccessMask = 0;
		toGl.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		toGl.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		toGl.srcQueueFamilyIndex = family;
		toGl.dstQueueFamilyIndex = VK_QUEUE_FAMILY_EXTERNAL;
		vkCmdPipelineBarrier(slot->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0,
			0, nullptr, 0, nullptr, 1, &toGl);
		vkEndCommandBuffer(slot->cmd);

		const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
		VkSubmitInfo submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
		submit.waitSemaphoreCount = waitRelease ? 1u : 0u;
		submit.pWaitSemaphores = &slot->release;
		submit.pWaitDstStageMask = &waitStage;
		submit.commandBufferCount = 1;
		submit.pCommandBuffers = &slot->cmd;
		submit.signalSemaphoreCount = 1;
		submit.pSignalSemaphores = &slot->ready;
		const VkResult res = vkQueueSubmit(dev->GetGraphicsQueue(), 1, &submit, slot->fence);

		std::lock_guard lock(s_sharedLock);
		if (res != VK_SUCCESS)
		{
			// Nothing was signalled; fall back to reading frames back.
			slot->state = SlotState::Free;
			slot->waitRelease = waitRelease;
			s_disabled.store(true);
			return false;
		}
		slot->submittedOnce = true;
		slot->state = SlotState::Published;
		s_published.push_back({index, w, h});
		g_statShared.fetch_add(1, std::memory_order_relaxed);
		return true;
	}

	bool GetSharedSlots(SharedSlotInfo out[kSharedSlots], uint64_t& generation)
	{
		std::lock_guard lock(s_sharedLock);
		if (!s_created || s_disabled.load())
			return false;
		generation = s_generation;
		for (u32 i = 0; i < kSharedSlots; i++)
			out[i] = s_info[i];
		// The caller owns (and closes) the handles from here on.
		for (SharedSlotInfo& info : s_info)
			info.memoryHandle = info.readySemaphore = info.releaseSemaphore = nullptr;
		s_handlesTaken = true;
		return true;
	}

	bool TakeSharedFrames(std::vector<SharedFrame>& frames, uint64_t& generation)
	{
		frames.clear();
		std::lock_guard lock(s_sharedLock);
		if (!s_created || s_disabled.load())
			return false;
		generation = s_generation;
		frames.swap(s_published);
		return true;
	}

	void ReleaseSharedSlot(uint64_t generation, uint32_t slot)
	{
		std::lock_guard lock(s_sharedLock);
		if (generation != s_generation || slot >= kSharedSlots)
			return;
		s_slots[slot].state = SlotState::Free;
		s_slots[slot].waitRelease = true;
	}

	void DisableSharedFrames()
	{
		s_disabled.store(true);
	}
} // namespace ps2x_gsbridge
