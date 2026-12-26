#ifndef PS2_GAME_BR4_FILES_H
#define PS2_GAME_BR4_FILES_H

#include "ps2_game_br4_changes.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Any file in Bloody Roar 4's archives, put in by mods: a fighter's moves and effects, the animations of scenes.
//
// A file goes by the name it has in the game, "chr/nag/0000.mot", whichever archive that is in. Costumes and
// stages are made from the archives with these changes, so theirs come on top.
//
// Files are taken whole, the mod that loads later wins, but for a fighter's moves (.mot): there only those that are
// not as in the game's file count, so that mods can change different moves of one fighter.
//
// A picture goes by the texture's name, "chr/nag/mune.png". It is for the textures of the models next to it in the
// mod, or without any for all textures with that name in the folder. "chr/nag/0000_ps2/mune.png" is only for the one
// in 0000_ps2.txd.
namespace ps2_game_br4_files
{
    using ps2_game_br4_changes::Bytes;
    using ps2_game_br4_changes::Log;
    using ps2_game_br4_changes::Read;

    // root: the folder of the game's files. False: the game has no file with that name.
    bool put(size_t layer, const std::string &name, const std::filesystem::path &file, const std::filesystem::path &root);
    // Everything in a folder, by its place there. Returns how many files the game knows.
    int loadFolder(size_t layer, const std::filesystem::path &folder, const std::filesystem::path &root, const Log &log);
    void dropLayer(size_t layer);
    // One of the game's own files by its name, "chr/nag/0000.mot", as it is on the disc; null: there is none. And the names
    // of all that start so, "chr/nag/0200".
    std::shared_ptr<const Bytes> original(const std::string &name, const std::filesystem::path &root);
    std::vector<std::string> startingWith(const std::string &start, const std::filesystem::path &root);
    void reset();

    // For the files of a folder ("chr/nag"): other than 0 with changes, and another one when those change.
    uint64_t stampOf(const std::string &folder);

    // An archive ("FPACK/CHR/NAG/1000.FPK", in any letters) with the changes; null: there are none in it.
    std::shared_ptr<const Bytes> file(const std::string &name, const Read &disc, const Log &log);
    // The same, or else the one on the disc. False: it cannot be read.
    bool read(const std::string &name, Bytes &out, const Read &disc, const Log &log);

    // Before a fight's files are loaded: the game remembers where its archives are on the disc, and that is another
    // place when a mod changes one, or not any more (a stage and an added copy of it). This puts in the right one
    // for the fighters' archives and those of the stage (1 to 11).
    using Place = std::function<bool(const std::string &name, uint32_t &lbn, uint32_t &size)>;
    void updatePlaces(uint8_t *ram, uint32_t ramSize, int stage, const Place &place);

    // The moves in changed that are not as in game, put into into. False: one of them is no file of moves.
    bool mergeMoves(Bytes &into, const Bytes &game, const Bytes &changed);
}

#endif
