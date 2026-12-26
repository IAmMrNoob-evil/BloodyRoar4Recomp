#ifndef PS2_GAME_BR4_MODELS_H
#define PS2_GAME_BR4_MODELS_H

#include "ps2_game_br4_changes.h"

#include <filesystem>
#include <string>

// Models of mods' own that hang on a fighter's bone (hats, weapons), in the form Bloody Roar 4 loads.
//
// From an .obj, which every modelling program writes, with its .mtl and pictures; in meters, up is y. Without an .mtl
// a picture with the .obj's name is the texture. A .dff of the game's is taken as it is, with the .txd next to it.
namespace ps2_game_br4_models
{
    using ps2_game_br4_changes::Bytes;
    using ps2_game_br4_changes::Read;

    struct Model
    {
        Bytes shape;    // a .dff with one bone, of the number asked for
        Bytes textures; // a .txd; can be empty
        int triangles = 0;
    };

    // tag: what the textures' names start with, up to 20 letters. False: problem says why.
    bool make(const std::filesystem::path &file, int bone, const std::string &tag, const Read &disc, Model &model, std::string &problem);
}

#endif
