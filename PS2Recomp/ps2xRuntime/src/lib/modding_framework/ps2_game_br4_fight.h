#ifndef PS2_GAME_BR4_FIGHT_H
#define PS2_GAME_BR4_FIGHT_H

#include "ps2_game_br4_costumes.h"
#include "ps2_game_br4_grid.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

// What a portrait of the character select grid has of its own in Bloody Roar 4's fights: the name under the
// health bar, and how much health and beast gauge there is. Also changing those for a fighter, or right now.
//
// The game has its fighters' names in one picture and its script (g_game2d) shows the piece that belongs to the
// fighter. A name of our own is another picture, loaded with the fight's own ones like those of character select.
namespace ps2_game_br4_fight
{
    using ps2_game_br4_costumes::Bytes;
    using ps2_game_br4_costumes::Chosen;
    using ps2_game_br4_costumes::Log;
    using ps2_game_br4_costumes::Read;

    // A fight is set up with these fighters; and any fight's files are loaded (also the demos', where nobody chose).
    void begin(const std::array<Chosen, 2> &chosen);
    void loading();
    // The portrait (its item) a side came from, in the fight that is set up or on; 0: none.
    int slotOf(int side);

    // Health and beast gauge of a fighter (PS2X_FIGHTER_*) whoever plays it; 0: as much as the game gives. Layered
    // like everything; what a portrait has counts before it.
    bool setHealth(size_t layer, int fighter, int health, int beast);
    void dropLayer(size_t layer);
    void reset();

    // The game works out a fighter's health for a round: before (a0 is the fighter in its memory) and after.
    constexpr uint32_t kHealth = 0x00139940u;
    struct Round
    {
        uint32_t fighter = 0;
        int life = 0, beast = 0; // what is left from the fight before, where the mode keeps that
    };
    Round healthBefore(const uint8_t *ram, uint32_t ramSize, uint32_t fighter);
    void healthAfter(uint8_t *ram, uint32_t ramSize, const Round &round);

    // Changes one of a fighter's values now (which: PS2X_VALUE_*); address is the fighter in the game's memory.
    bool set(uint8_t *ram, uint32_t ramSize, uint32_t address, int which, int value);

    // The game asks for a file: what it gets, or null for the one on the disc.
    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log);

    // The fight's script, as in ps2_game_br4_grid.
    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, uint32_t size);
    bool isOurs(const uint8_t *ram, uint32_t ramSize, uint32_t pc);
    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc);
}

#endif
