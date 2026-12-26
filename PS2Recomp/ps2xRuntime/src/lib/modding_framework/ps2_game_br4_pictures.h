#ifndef PS2_GAME_BR4_PICTURES_H
#define PS2_GAME_BR4_PICTURES_H

#include "ps2_game_br4_assets.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Pictures that mods add to Bloody Roar 4's character select: small ones for the grid, the big ones beside it
// and the names on those, and the stages of stage select, which is a part of it.
//
// The screen has all its pictures in one archive (fpack/game/0001.fpk) and its script gives each a number, 1 to 70
// of the 512 there are. When the game asks for that archive it gets one with the mods' pictures added, and the
// grid's code (ps2_game_br4_grid) has the script load them and give them the numbers from kFirst on. So nothing
// of the game's is replaced, and the file on the disc stays as it is. The added ones are in small files of their
// own: the game unpacks a file whole before it takes the textures out, and its memory has little to spare.
namespace ps2_game_br4_pictures
{
    using ps2_game_br4_assets::Bytes;
    using Read = std::function<bool(const std::string &name, Bytes &out)>; // a file of the game, "FPACK/GAME/..."
    using Log = std::function<void(const std::string &line)>;

    enum class Kind
    {
        Small, // 56x76, a portrait in the grid
        Big,   // 256x256, beside it; the left player's is mirrored, so it looks to the left
        Name,  // 256x64, the name on the big one
        Bar,   // 14 high, the name under the health bar; on the fight's screen (ps2_game_br4_fight)
        Stage  // 256x183, on stage select
    };
    struct Size
    {
        int width, height;
    };
    constexpr Size size(Kind kind)
    {
        return kind == Kind::Small ? Size{56, 76} : kind == Kind::Big ? Size{256, 256} : kind == Kind::Stage ? Size{256, 183} : Size{256, 64};
    }
    constexpr int kFirst = 128, kEnd = 512; // the numbers
    // What the game has memory for: 40 big ones, which leaves it 860 KB. (With too many it stops at PLEASE WAIT.)
    constexpr size_t kRoom = 40u * (256u * 256u + 1024u);

    // A picture of a mod (layer is its number); brought to its size when it is used. The same one again gives
    // the same id. 0: it cannot be read.
    int add(size_t layer, Kind kind, const std::filesystem::path &file);
    // The same with one of the game's pictures of that screen in new colours, by its texture's name.
    int add(size_t layer, Kind kind, const std::string &texture, const std::vector<ps2_game_br4_assets::Recolor> &colors);
    void drop(int picture);
    void dropLayer(size_t layer);
    void reset();

    std::filesystem::path pathOf(int picture); // empty: there is none with that id

    // Before a screen gives our numbers (128 up): takes them back from the screen before. The game frees all numbers
    // when a screen opens, but it stops when its count of used ones is down to 0, and it counts those again that it
    // freed earlier and that no picture had since; so the highest can stay taken, and a taken number keeps its old
    // picture.
    void freeNumbers(uint8_t *ram, uint32_t ramSize);

    // Its number on the screen that is open; 0 if it is not there (added after the screen opened).
    int number(int picture);
    // The script's instructions that load the pictures in the file and give them their numbers.
    std::vector<uint32_t> loading();

    // The game asks for a file: what it gets, or null for the one on the disc. Only the pictures in use (their
    // ids, the most important first) go in, as many as there is room for.
    std::shared_ptr<const Bytes> file(const std::string &name, const std::vector<int> &used, const Read &read, const Log &log);

    // The game's own big picture of a fighter (PS2X_FIGHTER_*), for painting on.
    bool original(int fighter, const Read &read, ps2_game_br4_assets::Image &image);
    bool original(const std::string &texture, const Read &read, ps2_game_br4_assets::Image &image); // any of that screen
}

#endif
