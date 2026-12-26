#pragma once

#include "raylib.h"

#include <string>
#include <utility>
#include <vector>

// Anti-aliasing and upscaling of the finished picture, right before it goes into the window. Works the same with every
// renderer, except SSAA, which the renderers on the graphics card do. The shaders are in the folder shaders; pack.py puts
// them into the game.
namespace ps2_antialiasing
{
    struct Setting
    {
        std::string name;  // the uniform in the shaders
        std::string label; // in the F2 menu
        float least = 0.0f, most = 1.0f, value = 0.0f;
        std::vector<std::pair<std::string, float>> steps; // names and what they stand for; value is then which one, from 0
        float amount() const;                             // what the shaders and drawing() get
    };

    struct Method
    {
        std::string id; // in the settings file
        std::string name, description;
        std::vector<Setting> settings;
        int times = -1;    // the setting that says how many times as wide and high the game is drawn and then shrunk
        int quality = -1;  // the setting the window's size is divided by to get the size the game is drawn in
        std::string error; // why it does not work, once it was tried
    };

    std::vector<Method> &methods();

    // "" is off.
    void choose(const std::string &id);
    const std::string &chosen();
    void reset(); // off, and every method's settings as they were made

    // How big the game has to be drawn for the chosen method; see ps2x_gsbridge::SetOutput. resolution: what the player
    // set, shownHeight: how high the picture is in the window.
    struct Drawing
    {
        float scale;
        int halvings;
    };
    Drawing drawing(int resolution, int shownHeight);

    // Window thread, outside of BeginDrawing. picture: its top-left width x height is used. window: how big it will be
    // shown. Changes width and height to those of the texture it returns; the same texture when it is off or fails.
    Texture2D apply(Texture2D picture, int &width, int &height, int windowWidth, int windowHeight);
}
