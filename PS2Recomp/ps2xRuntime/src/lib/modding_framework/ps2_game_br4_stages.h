#ifndef PS2_GAME_BR4_STAGES_H
#define PS2_GAME_BR4_STAGES_H

#include "ps2_game_br4_assets.h"
#include "ps2_game_br4_changes.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// Bloody Roar 4's stages, changed and added to by mods.
//
// The game has 11 stages, each an archive (fpack/stg/001/0000.fpk to 011) with its models, textures and moving
// parts. Much of its code goes by the stage's number: which parts move or break, the sounds, the walls. So an added
// stage is a copy of one of the 11 and keeps that number in the fight; only when the game asks for the archive
// it gets one that is made here from the game's and the changes of the mods. The files on the disc stay as they are.
//
// On stage select they are the items of the menu PS2X_MENU_STAGES: 1 to 11 the game's, 12 RANDOM, then the added
// ones, which show before RANDOM. Hiding, moving and renaming them goes through ps2_game_br4_menus like in every other menu. The
// game's script has its 12 pictures, their places and what each one means written out; with a mod's change in the
// list, code made here does that instead. It uses the same 12 elements for any number of stages, as only three or
// four are in the picture at once.
namespace ps2_game_br4_stages
{
    using ps2_game_br4_changes::Bytes;
    using ps2_game_br4_changes::Log;
    using ps2_game_br4_changes::Read;

    constexpr int kOwn = 11, kRandom = 12; // stages of the game; the item after them

    std::vector<std::string> names(); // of the game's items, in order

    // Changes; stage is the item's number, layer the mod's. 0 / false on failure.
    int add(size_t layer, const std::string &name, int base);
    // texture may have * in it. New colours for "*" also count for the picture on stage select, those for "preview"
    // only for that.
    bool setPicture(size_t layer, int stage, const std::string &texture, const std::filesystem::path &file);
    bool setFile(size_t layer, int stage, const std::string &name, const std::filesystem::path &file);
    bool recolor(size_t layer, int stage, const std::string &texture, const ps2_game_br4_assets::Recolor &how);
    // The picture on stage select, 256x183.
    bool setPreview(size_t layer, int stage, const std::filesystem::path &file);
    void dropLayer(size_t layer);
    void reset();

    // The stages in a folder, one folder each with a stage.ini. Returns how many there were.
    int loadFolder(size_t layer, const std::filesystem::path &folder, const Read &read, const Log &log);

    // What stage select shows, in order.
    struct Stage
    {
        int item = 0;
        int number = 0; // the game's stage it is or was made from; 0: RANDOM
        bool added = false;
        std::string name; // empty: as the game writes it
        int preview = 0;  // the id of its own picture (ps2_game_br4_pictures); 0: the game's
    };
    std::vector<Stage> shown();
    bool changed();              // whether that is not the game's own list any more
    std::vector<int> previews(); // the pictures in use
    int numberOf(int stage);     // 0: RANDOM, or there is no such stage
    int current();               // the stage of the fight, the last one loaded; 0: none yet

    // The game's memory. choosing: character select opens. prepare: before it sets up a fight that the players
    // chose for. load: before it loads the files of a fight on the stage with this number.
    void choosing();
    void prepare();
    void load(uint8_t *ram, uint32_t ramSize, int number);
    // The game asks for a file ("fpack/stg/007/0000.fpk"): what it gets, or null for the one on the disc.
    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log);

    // The script of stage select (it is in character select's), after it was unpacked; and our instructions in it.
    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, uint32_t size);
    bool isOurs(const uint8_t *ram, uint32_t ramSize, uint32_t pc);
    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc);
}

#endif
