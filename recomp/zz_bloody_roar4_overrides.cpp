// Bloody Roar 4 (US, SLUS_207.95) fixes. The zz_ name keeps it in the last unity batch, so editing it rebuilds little.
#include "game_overrides.h"
#include "ps2_runtime.h"

namespace
{
    // EndOfHeap is only called by the game's own sbrk. The game's allocator claims everything below it, which is the
    // same range the runtime's heap (movie callback blocks, GS packets) is carved from, so keep a piece for the runtime.
    void bloodyRoar4EndOfHeap(uint8_t *, R5900Context *ctx, PS2Runtime *runtime)
    {
        constexpr uint32_t kRuntimeHeapEnd = 0x01F00000u;
        constexpr uint32_t kRuntimeHeapBase = kRuntimeHeapEnd - 0x20000u;
        if (runtime->guestHeapBase() != kRuntimeHeapBase)
        {
            runtime->configureGuestHeap(kRuntimeHeapBase, kRuntimeHeapEnd);
        }
        setReturnU32(ctx, kRuntimeHeapBase);
        ctx->pc = getRegU32(ctx, 31);
    }

    void applyBloodyRoar4Overrides(PS2Runtime &runtime)
    {
        runtime.replaceFunction(0x002CB680u, bloodyRoar4EndOfHeap);

        // The analyzer named the rest of libmpeg but missed these two. Left as guest code they read flags that the
        // native decoder never sets, so a movie's decode thread never finishes.
        ps2_game_overrides::bindAddressHandler(runtime, 0x002DBC18u, "sceMpegIsEnd");
        ps2_game_overrides::bindAddressHandler(runtime, 0x002DBC28u, "sceMpegIsRefBuffEmpty");
    }
}

PS2_REGISTER_GAME_OVERRIDE("Bloody Roar 4 (US)", "SLUS_207.95", 0x00100008u, 0u, applyBloodyRoar4Overrides)
