#pragma once

// What Bloody Roar 4 (SLUS_207.95) keeps in memory about its fights, found by reverse engineering, for
// the mod API (get_match / get_fighter) and tools. All reads are of the PS2's main memory as the game
// left it; only setWidescreen writes.

#include "ps2x_mod_api.h"

#include <cstdint>
#include <string>

namespace ps2_game_br4
{
    // True for the executable name the runtime was started with (e.g. "SLUS_207.95").
    bool matches(const std::string &gameId);

    // Gives the camera the shape 16:9 or the game's own 4:3. The game reads it for every picture and only sets it when it
    // makes a camera (0x1156D8), so this is called all the time. The number is that of paul_met's PCSX2 patch.
    void setWidescreen(uint8_t *ram, uint32_t ramSize, bool on);

    // Fills match (state PS2X_MATCH_NONE outside fights); true during a fight.
    bool readMatch(const uint8_t *ram, uint32_t ramSize, ps2x_match &match);

    // Fills fighter for player 0 or 1; false outside fights.
    bool readFighter(const uint8_t *ram, uint32_t ramSize, int player, ps2x_fighter &fighter);

    // Which screen the game is on. The main loop (0x100228) switches on kTopState; in its state 8 the
    // session block at 0x3FEED0 holds the mode (+0x10) and the phase (+0x0C: 0 menus, 7 choosing
    // fighters or stage, 3 playing). Screens run as tasks in a ring at kTaskRing (+0 next, +8 the
    // function the game calls each frame); a UI panel is a task running kUiTask with its UI context at
    // +0x3C. Stage select adds a panel over character select, told apart by the script it runs.
    constexpr uint32_t kTopState = 0x003EE764;
    constexpr uint32_t kSessionPhase = 0x003FEEDC;
    constexpr uint32_t kSessionMode = 0x003FEEE0;
    constexpr uint32_t kPaused = 0x003EFDE0; // lower 16 bits: 15 while the pause menu is open, 0 or 8 in the slow motion after a knock-out
    constexpr uint32_t kTaskRing = 0x003EDEE8;
    constexpr uint32_t kUiTask = 0x00211558;
    constexpr uint32_t kUiTaskContext = 0x3C;
    constexpr uint32_t kUiTaskThreads = 0x28, kUiTaskScript = 0x38; // the script's threads and its file in memory
    constexpr uint32_t kScriptMessages = 0x14;                      // in the threads: where the script gets its messages
    // Stage select in its script: its first command, "store the place that gets the messages", and that place.
    constexpr uint32_t kStageSelectStart = 0x7810, kStoreMessages = 0x3F1D0809, kStageSelectMessages = 0xB9E0;

    bool readScreen(const uint8_t *ram, uint32_t ramSize, ps2x_screen &screen);

    // The fight HUD. Each piece is a group of elements in a UI context (a table of 0x1B8-byte elements,
    // each with a parent index). kHudAnimate runs one context, the one stored at kHudContextPointer: for
    // each element in turn it adds the parent's screen position to the element's own and draws it, with
    // $s2 pointing at the element. A picture is set up by kHudSprite (x, y in $f12, $f13; an x below
    // -1024 marks it off screen, which the draw then skips), given a size by kHudSpriteScale ($f12, $f13,
    // only when not 1) and drawn by one of four functions; text is drawn by one of the kHudText calls
    // (x, y in $f12, $f13, size in $f15, $f16).
    constexpr uint32_t kHudAnimate = 0x0020CA78;
    constexpr uint32_t kHudContextPointer = 0x00407668;
    constexpr uint32_t kHudSprite = 0x001A0D60;
    constexpr uint32_t kHudSpriteScale = 0x001A0E70;
    constexpr uint32_t kHudSpriteState = 0x00306150; // pointer to the picture being set up
    constexpr uint32_t kSpriteScaleX = 0x5C, kSpriteScaleY = 0x60;
    constexpr uint32_t kHudText[] = {0x001A0FD0, 0x001A1760, 0x001A1378, 0x001A2338};
    constexpr uint32_t kElementSize = 0x1B8;
    constexpr uint32_t kElementParent = 0x20; // index of the parent element, -1 for none
    constexpr uint32_t kElementX = 0x70, kElementY = 0x74;             // relative to the parent
    constexpr uint32_t kElementScreenX = 0x78, kElementScreenY = 0x7C; // in the 640x448 screen

    struct HudRoot
    {
        int part;         // PS2X_HUD_*
        uint32_t element; // the element with no parent that the rest of the piece hangs from
        bool whole = false; // every element of the context is the piece (its pictures hang from nothing)
    };

    // The HUD pieces (at most 2) whose top elements are in the context at that address.
    int hudRoots(const uint8_t *ram, uint32_t ramSize, uint32_t context, HudRoot roots[2]);

    // A HUD piece's English name, for logs and menus.
    const char *hudPartName(int part);
}
