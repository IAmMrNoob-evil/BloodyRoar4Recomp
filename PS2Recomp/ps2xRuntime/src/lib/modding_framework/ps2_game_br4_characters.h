#ifndef PS2_GAME_BR4_CHARACTERS_H
#define PS2_GAME_BR4_CHARACTERS_H

#include "ps2_game_br4_changes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

// Characters of the mods' own in Bloody Roar 4: a slot of character select with a folder of files behind it.
//
// The folder is like one of the game's, chr/nag: 0000_ps2.dff, 0000_ps2.txd, 0010_ps2.dff (the beast) for the main
// costume, 0100... for a second one, 0000.mot the moves, 0000.seq the script, 10xx the effects, 3100 the voice. What is
// not in it comes from the fighter the character is based on.
//
// In a fight the character runs with the number of that fighter, because the game's code and tables go by it. Only the
// names of the files that all costumes share are other ones for the side of the character ("chr/fan/..." for player 1,
// "chr/gan/..." for player 2: folders of fighters that were cut, so nobody else has them). So the fighter it is based
// on, on the other side, keeps its own.
namespace ps2_game_br4_characters
{
    using ps2_game_br4_changes::Bytes;
    using ps2_game_br4_changes::Log;
    using ps2_game_br4_changes::Read;

    // The files of a folder for a slot (its item) with this fighter in it; layer is the mod's number, root the folder of the
    // game's files. A character.ini in it can borrow files of the game: "0000.mot = chr/ali/0000.mot", or all of a costume:
    // "0000 = chr/nag/0200". False: there is no such folder.
    bool add(size_t layer, int item, int fighter, const std::filesystem::path &folder, const std::filesystem::path &root, const Log &log, bool again = false);
    // While the game runs: reads the folders of a mod's characters again where files came or went, and loads the new
    // folders in its folder chr. Returns how many characters that were; the next fight has them.
    int lookAgain(size_t layer, const std::filesystem::path &folder, const std::filesystem::path &root, const Log &log);
    // A number that changes when a file in the character's folder is saved, comes or goes. 0: it has no folder.
    uint64_t savedStamp(int item);
    // The character with the lowest item above this one; 0: no more.
    int next(int item);
    // A mod's folder chr: every folder in it with a character.ini that says "base = nagi" is a character, with a slot made
    // here. Its pictures are small.png, big.png, name.png and bar.png. Returns how many.
    // "partner = rin" (a folder beside it, or a fighter) and "hidden = 1" (not on character select) make pairs.
    int loadFolder(size_t layer, const std::filesystem::path &folder, const std::filesystem::path &root, const Log &log, bool again = false);
    // Who comes along with a slot, as Mana does with Ryoho: another slot (partner), or a fighter of the game with a costume.
    void setPartner(size_t layer, int item, int partner, int fighter, int costume);
    struct Partner
    {
        int item = 0, fighter = 0, costume = 0; // fighter 0: none; costume is its id
    };
    Partner partnerOf(int item);
    void dropLayer(size_t layer);
    void reset();

    // Before a fight's files are loaded: the slots both sides come from (0: none) and their fighters, then their partners'.
    void load(uint8_t *ram, uint32_t ramSize, const std::array<int, 4> &items, const std::array<int, 4> &fighters);

    // The game writes the name of a pack or of a file, and runs a script command of its file group (which has the names
    // that a script asks for). before: remembers who asks (the registers a0 up and ra); after: puts in the other name.
    constexpr uint32_t kPackName = 0x0013B228u, kFileName = 0x0013AF08u, kFileCommand = 0x001F97F0u;
    struct Call
    {
        uint32_t a0, a1, a2, a3, t0, ra;
        uint32_t s0, s2; // of the function that asks
    };
    void command(const uint8_t *ram, uint32_t ramSize, uint32_t script);
    void before(const uint8_t *ram, uint32_t ramSize, bool pack, const Call &call);
    void after(uint8_t *ram, uint32_t ramSize);

    // The game asks for a file ("fpack/chr/fan/1000.fpk"): what it gets, or null.
    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log);
}

#endif
