// SPDX-License-Identifier: GPL-3.0+
// The runtime's only view of PCSX2's GS. Kept free of PCSX2 headers so the
// runtime never has to compile against them. Every call is thread-safe.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps2x_gsbridge
{
    enum class Renderer : int
    {
        Vulkan = 0,
        D3D11 = 1,
        D3D12 = 2,
        Software = 3, // draws on the processor; the graphics card only finishes the picture
    };
    const char *RendererName(Renderer renderer);

    // The PS2's display registers in the order of 0x12000000..0x120000E0:
    // PMODE SMODE1 SMODE2 SRFSH SYNCH1 SYNCH2 SYNCV DISPFB1 DISPLAY1 DISPFB2 DISPLAY2
    // EXTBUF EXTDATA EXTWRITE BGCOLOR.
    constexpr int kDisplayRegCount = 15;

    bool Open(Renderer renderer, std::string *error);

    // How big the picture is drawn: scale times as wide and high as the PS2's (the software renderer always draws 1).
    // Before it is handed over it is made half as big `halvings` times, and as long as it stays at least showHeight high.
    // Also before Open, and stays for the next one.
    void SetOutput(float scale, uint32_t halvings, uint32_t showHeight);
    void Close();
    bool IsOpen();

    // A GIF packet. path is 1, 2 or 3; sizeBytes is a multiple of 16. Path 4 is for packets of our own: the game's
    // can be in the middle of a command, which goes on in its path's next packet.
    void Transfer(int path, const uint8_t *data, uint32_t sizeBytes);

    // GS to EE transfer (TRXDIR = 1, already sent through Transfer): fills dst.
    void ReadFIFO(uint8_t *dst, uint32_t sizeQwords);

    // The GS's 4 MiB local memory, for handing it to or from another renderer.
    void SaveLocalMemory(uint8_t *dst, uint32_t sizeBytes);
    void LoadLocalMemory(const uint8_t *src, uint32_t sizeBytes);

    // End of a frame: copies the display registers in, lets the GS finish the frame
    // and keeps the shown picture for TakeFrame. field is 0 or 1.
    // keepFrame false: finish the frame but keep showing the previous picture (display off).
    void VSync(const uint64_t displayRegs[kDisplayRegCount], uint32_t field, bool keepFrame = true);

    // Counters since the start, for the speed log.
    struct Stats
    {
        uint64_t framesShared = 0;   // frames handed to the window on the graphics card
        uint64_t framesDropped = 0;  // the window had not taken the older ones yet
        uint64_t framesReadBack = 0; // frames copied to main memory instead
        uint64_t gpuWaitNs = 0;      // time this thread waited for the graphics card
        uint64_t fifoReads = 0;      // GS-to-game picture reads (each waits for the card)
        uint64_t fifoReadNs = 0;
    };
    Stats GetStats();

    // The latest picture as RGBA8 rows of width*4 bytes; serial grows by one per VSync. When serial already is that of
    // the latest one, rgba is left alone. A picture is handed out once: rgba's old memory is used for a later one.
    bool TakeFrame(std::vector<uint8_t> &rgba, uint32_t &width, uint32_t &height, uint64_t &serial);

    const char *LastError();

    // Frames shared with the window's OpenGL context (Windows, when the driver allows it), so
    // the picture never leaves the graphics card. While these are in use TakeFrame gets nothing.
    constexpr uint32_t kSharedSlots = 3;
    struct SharedSlotInfo
    {
        void *memoryHandle = nullptr;     // Win32 handles; the caller closes them after importing
        uint64_t memorySize = 0;          // a dedicated allocation
        void *readySemaphore = nullptr;   // signalled when a frame is in the image
        void *releaseSemaphore = nullptr; // the window signals it when done copying
        uint32_t width = 0;               // RGBA8 image size (frames use the top-left part)
        uint32_t height = 0;
    };
    struct SharedFrame
    {
        uint32_t slot;
        uint32_t width;
        uint32_t height;
    };
    // Once per generation: the slots' handles. False when frames are not shared.
    bool GetSharedSlots(SharedSlotInfo out[kSharedSlots], uint64_t &generation);
    // Frames finished since the last call, oldest first. For each: wait "ready" (in OpenGL),
    // use it, signal "release", flush, then ReleaseSharedSlot.
    bool TakeSharedFrames(std::vector<SharedFrame> &frames, uint64_t &generation);
    void ReleaseSharedSlot(uint64_t generation, uint32_t slot);
    // The window could not use them: go back to reading frames back.
    void DisableSharedFrames();
}
