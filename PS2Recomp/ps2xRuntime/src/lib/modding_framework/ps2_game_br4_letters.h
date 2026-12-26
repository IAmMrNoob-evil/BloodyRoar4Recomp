#ifndef PS2_GAME_BR4_LETTERS_H
#define PS2_GAME_BR4_LETTERS_H

#include "ps2_game_br4_assets.h"

#include <string>

// Names in the letters Bloody Roar 4 has under the health bars. The game only has whole names, in one picture;
// this takes them apart and draws the letters that no fighter needs in the same way.
namespace ps2_game_br4_letters
{
    constexpr int kHeight = 14;

    // names is the game's picture (name.png). Letters, digits and & - . ' ! ; anything else is a space. A name
    // wider than most is made narrower.
    ps2_game_br4_assets::Image draw(const ps2_game_br4_assets::Image &names, const std::string &text, int most);
}

#endif
