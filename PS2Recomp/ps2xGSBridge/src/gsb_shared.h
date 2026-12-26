// SPDX-License-Identifier: GPL-3.0+
// Shared-frame hooks used by gsb_bridge.cpp (see gsb_shared.cpp).
#pragma once

#include <atomic>
#include <cstdint>

class GSTexture;

namespace ps2x_gsbridge
{
	void SharedFramesCreate(float scale); // after the Vulkan device opens; scale: times as big as the PS2 draws
	void SharedFramesDestroy(); // before it closes
	// Shares the shown frame with the window; false means read it back instead.
	bool SharedFramesPublish(GSTexture* current);

	// Speed log counters.
	extern std::atomic<uint64_t> g_statShared, g_statDropped, g_statGpuWaitNs;
}
