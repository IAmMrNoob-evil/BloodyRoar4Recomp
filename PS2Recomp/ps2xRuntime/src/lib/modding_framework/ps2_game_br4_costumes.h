#ifndef PS2_GAME_BR4_COSTUMES_H
#define PS2_GAME_BR4_COSTUMES_H

#include "ps2_game_br4_assets.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Bloody Roar 4's costumes, changed and added to by mods.
//
// The game asks for a costume by its number: fpack/chr/nag/0100.fpk is Nagi's costume 1, with her models and
// textures. An added costume gets the next free number of its fighter on character select. In a fight the game
// only knows the numbers 0 to 3 (it hangs with higher ones), and some of a fighter's scripts go by them. So
// before a fight an added costume gets the number of the one it was made from, or another that nobody has, and
// when the game asks for that file it gets one that is made here from its own and the changes of the mods. The
// files on the disc stay as they are, and a mod only has to bring what is different.
namespace ps2_game_br4_costumes
{
    using ps2_game_br4_assets::Bytes;
    using Read = std::function<bool(const std::string &name, Bytes &out)>; // a file of the game, "FPACK/CHR/..."
    using Log = std::function<void(const std::string &line)>;

    constexpr int kMost = 100;    // per fighter, the game's own included
    constexpr int kFightNumbers = 4; // what the game can load

    // Costumes go by an id that stays the same whatever other mods add. Every change is its mod's (layer is the
    // mod's number) and they are made one after another, the mod that loads later last. 0 / false on failure.
    // last: behind those of all mods, so that no costume gets another number while a fight runs.
    int add(size_t layer, int fighter, const std::string &name, int base, bool last = false);
    // Takes back every file, picture and color that a layer gave a costume.
    void clear(size_t layer, int costume);
    int find(int fighter, int number); // the id of the costume with that number, the game's own ones too
    // texture may have * in it. For a fighter of two files (Ryoho & Mana), "man/name" is only in that one.
    bool setPicture(size_t layer, int costume, const std::string &texture, const std::filesystem::path &file);
    bool setFile(size_t layer, int costume, const std::string &name, const std::filesystem::path &file);
    bool setFile(size_t layer, int costume, const std::string &name, std::shared_ptr<const Bytes> contents);
    bool recolor(size_t layer, int costume, const std::string &texture, const ps2_game_br4_assets::Recolor &how);
    // The big picture on character select while the costume is chosen.
    bool setPortrait(size_t layer, int costume, const std::filesystem::path &file);
    void dropLayer(size_t layer);
    void reset();

    // The costumes in a folder, one folder each with a costume.ini. Returns how many there were.
    int loadFolder(size_t layer, const std::filesystem::path &folder, const Read &read, const Log &log);

    int count(int fighter);                       // with the added ones
    int numberOf(int costume);                    // of a costume's id; -1: none has it
    bool added(int fighter, int number);          // whether that number is a mod's
    std::string name(int fighter, int number);    // of an added one
    bool any();                                   // whether any mod added one
    int portrait(int fighter, int number);        // the id of its big picture (ps2_game_br4_pictures); 0: none
    std::vector<int> portraits();                 // all of these in use
    int fighterCalled(const std::string &name);   // "nagi", "Ryoho & Mana"; 0: none

    // The numbers in the game's memory. prepare: before it sets up a fight from what the players chose
    // (kPrepare). load: before it loads the fighters' files (kLoad), side 0 and 1 with these fighters and
    // costumes. choosing: character select opens, which goes by all costumes.
    constexpr uint32_t kPrepare = 0x00130B58u, kLoad = 0x00130540u;
    // Who was chosen for a side, with the costume's number on character select (fighter 0: the game chooses).
    struct Chosen
    {
        int fighter = 0, number = 0;
    };
    std::array<Chosen, 2> prepare(uint8_t *ram, uint32_t ramSize);
    // One more in the fight that prepare set up, for a partner: the number the game has for it there, -1 if none is left.
    int wear(int costume);
    void load(uint8_t *ram, uint32_t ramSize, const int (&fighters)[2], const int (&numbers)[2]);
    void choosing(uint8_t *ram, uint32_t ramSize);

    // The game asks for a file ("fpack/chr/nag/0300.fpk"): what it gets, or null for the one on the disc.
    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log);
}

#endif
