#ifndef PS2_VU_THREAD_H
#define PS2_VU_THREAD_H

#include <cstdint>
#include <functional>

// VIF1 transfers and the VU1 programs they start can run on their own thread while the game thread
// carries on (PCSX2 calls this MTVU). The game thread hands each VIF1 DMA transfer over and goes on.
// Before it touches anything that work also touches (VIF1 and GIF registers, VU1 memory, the GS, a
// PATH3 transfer, the next vblank) it waits for the VU1 thread to finish everything handed over, so
// it sees exactly what it would have seen had the work been done on the spot.
//
// Off in the library; the game turns it on at start unless the F2 setting "vu1_thread" is 0.
// PS2X_MTVU=0/1 overrides both.
namespace ps2_vu_thread
{
    enum class Reason : uint8_t
    {
        Registers,   // VIF1/GIF register, FIFO or VU1 memory access
        GsRegisters, // GS privileged register access
        Path3,       // a GIF transfer or another GS packet from the game thread
        Gs,          // the GS used directly (kernel calls)
        VBlank,
        Other,
        Count
    };

    bool enabled();
    // Takes effect with the next transfer; work already handed over is still waited for.
    void setEnabled(bool on);
    // The VU1 thread itself never waits for itself.
    bool onWorker();
    // True while handed-over work is still running.
    bool busy();
    // Waits until all handed-over work is done. Does nothing on the VU1 thread or when idle.
    void sync(Reason reason);
    // Decides on the game thread whether a VIF1 transfer may go to the VU1 thread (the debug stop
    // bits make the game thread's VPU_STAT depend on how the program ends, so those run on the spot).
    void setGate(std::function<bool()> gate);
    bool gateOpen();
}

#endif
