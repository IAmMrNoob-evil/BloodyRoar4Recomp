#ifndef PS2_GAME_BR4_CHANGES_H
#define PS2_GAME_BR4_CHANGES_H

#include "ps2_game_br4_assets.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

// What mods change in the archives of Bloody Roar 4, for everything that is made of one: costumes, stages.
//
// A change is one step (a file, a picture or new colours) for one thing (owner: the costume's or stage's id) by one
// mod (layer: its number). They are kept in the order the mods load and made one after another, on a copy of the
// game's archive, so mods can change the same thing side by side and the later one shows where they meet.
namespace ps2_game_br4_changes
{
    using ps2_game_br4_assets::Bytes;
    using Read = std::function<bool(const std::string &name, Bytes &out)>; // a file of the game, "FPACK/CHR/..."
    using Log = std::function<void(const std::string &line)>;

    struct Change
    {
        enum Kind
        {
            File,
            Recolor,
            Picture
        };
        size_t layer;
        int owner;
        Kind kind;
        std::string target; // the file's or texture's name, in small letters; may have * in it
        std::filesystem::path file{};
        ps2_game_br4_assets::Recolor recolor{};
        std::shared_ptr<const Bytes> contents{}; // of a File that is no file on the PC but one of the game's
    };
    using Changes = std::vector<Change>;

    // Puts a change after those of the mods before it; one like it from the same mod goes. False: it has no target.
    bool put(Changes &all, Change made);
    Changes of(const Changes &all, int owner);
    // Goes up with revision and when a mod's file is saved, so that an edited picture shows at the next loading.
    uint64_t stampOf(const Changes &changes, uint64_t revision);

    // Whether a change is for this file or texture. A target "man/name" is only for the folder "man".
    bool isFor(const Change &one, const std::string &folder, const std::string &name);
    // Makes the changes in an archive; those that were for something in it are put in used.
    bool contentsOf(const Change &one, Bytes &out); // of a File
    void apply(ps2_game_br4_assets::Archive &archive, const std::string &folder, const Changes &changes, std::set<const Change *> &used, const Log &log);
    // Writes an archive's textures as pictures, for painting; never over one that is there. Returns how many.
    int exportTextures(const ps2_game_br4_assets::Archive &archive, const std::filesystem::path &folder);

    // The folders in a folder that have a file with this name, in order.
    std::vector<std::filesystem::path> foldersWith(const std::filesystem::path &folder, const std::string &file);
    std::vector<std::filesystem::path> filesIn(const std::filesystem::path &folder);
    // The lines "key = value" of an .ini; the value of "recolor".
    std::vector<std::pair<std::string, std::string>> readIni(const std::filesystem::path &file);
    bool readRecolor(const std::string &value, ps2_game_br4_assets::Recolor &how);
    bool isPicture(const std::filesystem::path &file);

    std::string lower(std::string text);
    std::string upper(std::string text);
    std::string trimmed(const std::string &text);
    std::string utf8(const std::filesystem::path &path);
    std::string leaf(const std::string &name); // "0000_ps2.txd" of "stg/001/0000_ps2.txd"
    std::string extensionOf(const std::string &name); // "txd"
}

#endif
