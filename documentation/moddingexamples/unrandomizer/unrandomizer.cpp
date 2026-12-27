/* Unrandomizer: the same fight goes the same way every time. Made for fights between two computer opponents (COM Battle);
 * against a player it only does what that player leaves it: other button presses make another fight.
 * The game has one row of random numbers, and its start number decides all that follow. A computer opponent takes the
 * start of a row of its own out of it when it is made. So this mod sets that start number at both places.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <fstream>

static int fight = 1;                /* another number gives another fight */
static uint32_t step = 0;            /* steps of the fighters in this fight; stands still in the pause menu */
static uint32_t made[2] = {0, 0};    /* computer opponents made for this fight, per player */
static bool wasOn = false;

static void save() { std::ofstream(global.modFolder + "unrandomizer.txt") << fight << "\n"; }

/* Mixed well, so that numbers close to each other give rows that have nothing in common. */
static void startNumber(uint32_t when, uint32_t what)
{
    uint32_t x = static_cast<uint32_t>(fight) * 0x9E3779B1u ^ when * 0x85EBCA6Bu ^ what * 0xC2B2AE35u;
    x = (x ^ (x >> 15)) * 0x2C1B3C6Du;
    x = (x ^ (x >> 12)) * 0x297A2D39u;
    memory.write<uint32_t>(0x3EDE90, x ^ (x >> 15));
}

static uint32_t playerOf(const Call &call) { return memory.read<uint32_t>(static_cast<uint32_t>(call.arg1) + 0x4) & 1u; }

void start()
{
    std::ifstream(global.modFolder + "unrandomizer.txt") >> fight;
    fight = std::clamp(fight, 1, 100);

    /* The computer opponent of a fighter. */
    hooks.before(0x12FD08, [](Call &call) {
        const uint32_t player = playerOf(call);
        if (memory.read<uint32_t>(static_cast<uint32_t>(call.arg1) + 0x44) == 0)
            startNumber(made[player]++, 1 + player);
    });
    /* Every frame, before the controllers are read. */
    hooks.before(0x106CB8, [](Call &) {
        const bool on = memory.read<uint32_t>(0x2FF21C) != 0;
        if (wasOn && !on)
            step = made[0] = made[1] = 0;
        wasOn = on;
        if (on)
            startNumber(step, 3);
    });
    /* The three steps of a fighter: buttons, times, moves. Effects take a different number of random numbers
     * from one time to the next, so each step gets its own start. */
    hooks.before(0x1416B0, [](Call &call) {
        const uint32_t player = playerOf(call);
        if (wasOn && player == 0)
            ++step;
        if (wasOn)
            startNumber(step, 4 + player);
    });
    hooks.before(0x141800, [](Call &call) { if (wasOn) startNumber(step, 6 + playerOf(call)); });
    hooks.before(0x142280, [](Call &call) { if (wasOn) startNumber(step, 8 + playerOf(call)); });

    events.settings([] {
        if (ui.slider("Fight", fight, 1, 100))
            save();
        ui.text("Two computer opponents fight the same fight again. Another number is another fight.\nIt counts from the next fight on.");
    });
#ifdef TRACE
    hooks.after(0x142280, [](Call &) {
        static std::ofstream out(global.modFolder + "trace.txt");
        const uint32_t a = memory.read<uint32_t>(0x3FFE28), b = memory.read<uint32_t>(0x3FFE2C);
        if (!wasOn || !a || !b) return;
        out << step << std::hex;
        for (uint32_t f : {a, b}) for (uint32_t o : {0x3C0u, 0x3C4u, 0x3C8u, 0x4C0u, 0x4CCu, 0x470u}) out << ' ' << memory.read<uint32_t>(f + o);
        for (uint32_t f : {a, b}) { const uint32_t brain = memory.read<uint32_t>(f + 0x44); out << " b" << (brain ? memory.read<uint32_t>(brain + 0x10) : 0); }
        out << std::dec << " made " << made[0] << made[1] << '\n';
    });
#endif
}
