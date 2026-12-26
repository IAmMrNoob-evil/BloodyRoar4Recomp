#include "ps2_antialiasing.h"
#include "runtime/ps2_picture.h"

#include "rlgl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <sstream>

// SMAA's two helper pictures, as its authors ship them.
#include "shaders/smaa/AreaTex.h"
#include "shaders/smaa/SearchTex.h"

namespace ps2_antialiasing
{

    namespace
    {
        struct Pass
        {
            std::string file; // in the folder shaders
            bool window = false; // as big as in the window; otherwise as big as the game's picture
            Shader shader{};
            RenderTexture2D target{};
        };

        // A helper picture for the shaders.
        struct Extra
        {
            std::string name; // the sampler2D
            Texture2D texture{};
        };

        struct File
        {
            const char *name;
            std::vector<const char *> pieces;
        };
        const std::vector<File> &files()
        {
            static const std::vector<File> s_files = {
#include "shaders.inc"
            };
            return s_files;
        }

        std::vector<Method> makeMethods()
        {
            const auto slider = [](const char *name, const char *label, float least, float most, float normal) {
                return Setting{name, label, least, most, normal, {}};
            };
            const auto steps = [](const char *name, const char *label, int normal, std::vector<std::pair<std::string, float>> list) {
                const float last = static_cast<float>(list.size() - 1);
                return Setting{name, label, 0.0f, last, static_cast<float>(normal), std::move(list)};
            };
            std::vector<Method> made(5);
            made[0] = {"smooth_edges", "Smooth edges", "Finds the stairs along edges and blends them away. Costs almost nothing.",
                       {slider("strength", "Strength", 0, 1, 1), slider("threshold", "How strong an edge has to be", 0.02f, 0.3f, 0.06f)}};
            made[1] = {"fxaa", "FXAA", "The well-known fast one. Smooths everything a little, small text too.",
                       {slider("softness", "Softness", 0, 1, 0.75f), slider("threshold", "How strong an edge has to be", 0.03f, 0.35f, 0.06f)}};
            made[2] = {"smaa", "SMAA", "Smooths edges by their shape and keeps the rest sharp.",
                       {slider("edge_strength", "How strong an edge has to be", 0.02f, 0.3f, 0.05f)}};
            made[3] = {"ssaa", "SSAA", "Draws the game bigger and shrinks it to the resolution above. The best looking and the slowest. Needs Vulkan or Direct3D.",
                       {steps("samples", "Times as wide and high", 0, {{"2x", 2.0f}, {"4x", 4.0f}, {"8x", 8.0f}})}};
            made[3].times = 0;
            made[4] = {"fsr1", "FSR 1", "Draws the game smaller than the window, makes it as big and sharpens it.",
                       {steps("quality", "Quality", 2, {{"Performance", 2.0f}, {"Balanced", 1.7f}, {"Quality", 1.5f}, {"Ultra Quality", 1.3f}}),
                        slider("sharpness", "Sharpness", 0, 1, 0.9f), slider("smooth_first", "Smooth the edges first", 0, 1, 1)}};
            made[4].quality = 0;
            return made;
        }

        // Each shader works on the result of the one before.
        std::vector<Pass> passesOf(const std::string &id)
        {
            if (id == "smooth_edges")
                return {{"smooth_edges/smooth_edges.frag"}};
            if (id == "fxaa")
                return {{"fxaa/fxaa.frag"}};
            if (id == "smaa")
                return {{"smaa/edges.frag"}, {"smaa/weights.frag"}, {"smaa/blend.frag"}};
            if (id == "fsr1")
                return {{"fsr1/smooth.frag"}, {"fsr1/easu.frag", true}, {"fsr1/rcas.frag", true}};
            return {}; // SSAA: the renderer does it, see drawing()
        }

        std::string s_chosen;
        std::vector<Pass> s_passes;
        std::vector<Extra> s_extras;
        RenderTexture2D s_cut{}; // the game's picture alone, when its texture is bigger
        bool s_reload = false;
        int s_frame = 0;

        std::string trimmed(const std::string &text)
        {
            const size_t first = text.find_first_not_of(" \t\r\n");
            return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
        }

        // The text of a shader, with the files it includes from its own folder.
        bool readShader(const std::string &file, std::string &text, std::string &error, int depth = 0)
        {
            const File *found = nullptr;
            for (const File &one : files())
                if (file == one.name)
                    found = &one;
            if (!found || depth > 8)
            {
                error = "cannot read " + file;
                return false;
            }
            std::string whole;
            for (const char *piece : found->pieces)
                whole += piece;
            std::istringstream in(whole);
            for (std::string line; std::getline(in, line);)
            {
                const std::string words = trimmed(line);
                const size_t first = words.find('"'), last = words.rfind('"');
                if (words.rfind("#include", 0) == 0 && first != last)
                {
                    if (!readShader(file.substr(0, file.find('/') + 1) + words.substr(first + 1, last - first - 1), text, error, depth + 1))
                        return false;
                }
                else
                    text += line + "\n";
            }
            return true;
        }

        void unload()
        {
            for (Pass &pass : s_passes)
            {
                if (pass.shader.id && pass.shader.id != rlGetShaderIdDefault())
                    UnloadShader(pass.shader);
                if (pass.target.id)
                    UnloadRenderTexture(pass.target);
            }
            s_passes.clear();
            for (Extra &extra : s_extras)
                if (extra.texture.id)
                    UnloadTexture(extra.texture);
            s_extras.clear();
        }

        bool loadExtra(const char *name, const unsigned char *bytes, int width, int height, int each)
        {
            Image image = GenImageColor(width, height, BLACK);
            uint8_t *const to = static_cast<uint8_t *>(image.data);
            for (int i = 0; i < width * height * each; ++i)
                to[i / each * 4 + i % each] = bytes[i];
            const Texture2D texture = LoadTextureFromImage(image);
            UnloadImage(image);
            if (!texture.id)
                return false;
            SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(texture, TEXTURE_WRAP_CLAMP);
            s_extras.push_back({name, texture});
            return true;
        }

        bool sized(RenderTexture2D &target, int width, int height)
        {
            if (target.id && target.texture.width == width && target.texture.height == height)
                return true;
            if (target.id)
                UnloadRenderTexture(target);
            target = LoadRenderTexture(width, height);
            if (!target.id)
                return false;
            SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(target.texture, TEXTURE_WRAP_CLAMP);
            return true;
        }

        Method *current()
        {
            for (Method &method : methods())
                if (method.id == s_chosen)
                    return &method;
            return nullptr;
        }

        void fail(Method &method, const std::string &why)
        {
            unload();
            method.error = why;
            std::cerr << "[antialiasing] " << method.id << ": " << why << std::endl;
        }

        void load(Method &method)
        {
            unload();
            method.error.clear();
            s_passes = passesOf(method.id);
            if (method.id == "smaa" && !(loadExtra("areaTex", areaTexBytes, AREATEX_WIDTH, AREATEX_HEIGHT, 2) &&
                                         loadExtra("searchTex", searchTexBytes, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, 1)))
                return fail(method, "the graphics card has no memory left for it");
            std::string uniforms;
            for (const Setting &setting : method.settings)
                uniforms += "uniform float " + setting.name + ";\n";
            for (const Extra &extra : s_extras)
                uniforms += "uniform sampler2D " + extra.name + ";\n";
            for (Pass &pass : s_passes)
            {
                std::string text, error;
                if (!readShader(pass.file, text, error))
                    return fail(method, error);
                const std::string ours = "in vec2 fragTexCoord;\n"
                                         "#define uv fragTexCoord\n"
                                         "out vec4 color;\n"
                                         "uniform sampler2D texture0;\n"
                                         "#define picture texture0\n"
                                         "uniform sampler2D original;\n"
                                         "uniform vec2 pictureSize;\n"
                                         "uniform vec2 originalSize;\n"
                                         "uniform vec2 outputSize;\n"
                                         "uniform int frame;\n" +
                                         uniforms + "#line 1\n" + text;
                // The newest one the graphics card's driver takes; FSR needs more than 330 has.
                for (const char *version : {"#version 430\n", "#version 330\n"})
                {
                    pass.shader = LoadShaderFromMemory(nullptr, (version + ours).c_str());
                    if (pass.shader.id && pass.shader.id != rlGetShaderIdDefault())
                        break;
                    pass.shader = {};
                }
                if (!pass.shader.id)
                    return fail(method, pass.file + " has a mistake; the game's log says where");
            }
            std::cerr << "[antialiasing] " << method.id << " is on" << std::endl;
        }

        void draw(Texture2D from, float width, float height, RenderTexture2D &to)
        {
            // The other way up, so that row 0 is the top of the picture here too, like in the game's.
            DrawTexturePro(from, Rectangle{0, 0, width, -height},
                           Rectangle{0, 0, static_cast<float>(to.texture.width), static_cast<float>(to.texture.height)},
                           Vector2{0, 0}, 0, WHITE);
        }
    }

    std::vector<Method> &methods()
    {
        static std::vector<Method> s_methods = makeMethods();
        return s_methods;
    }
    const std::string &chosen() { return s_chosen; }

    void choose(const std::string &id)
    {
        s_chosen = id;
        s_reload = true;
    }

    void reset()
    {
        methods() = makeMethods();
        choose("");
    }

    float Setting::amount() const
    {
        if (steps.empty())
            return value;
        return steps[static_cast<size_t>(std::clamp(std::lround(value), 0l, static_cast<long>(steps.size()) - 1))].second;
    }

    Drawing drawing(int resolution, int shownHeight)
    {
        Drawing made{static_cast<float>(resolution), 0};
        const Method *const method = current();
        if (method && method->quality >= 0)
        {
            // In quarters, so that the window can be dragged without a new size for every pixel.
            const float times = static_cast<float>(shownHeight) / ps2_picture::kHeight / method->settings[method->quality].amount();
            made.scale = std::clamp(std::round(times * 4.0f) / 4.0f, 1.0f, static_cast<float>(ps2_picture::kMost));
        }
        if (method && method->times >= 0)
            for (float left = method->settings[method->times].amount(); left >= 2.0f && made.scale * 2.0f <= ps2_picture::kMost; left /= 2.0f)
                made.scale *= 2.0f, ++made.halvings;
        return made;
    }

    Texture2D apply(Texture2D picture, int &width, int &height, int windowWidth, int windowHeight)
    {
        Method *const method = current();
        if (s_reload)
        {
            s_reload = false;
            unload();
            if (method)
                load(*method);
        }
        if (!method || s_passes.empty() || width < 1 || height < 1 || windowWidth < 1 || windowHeight < 1)
            return picture;

        rlDisableColorBlend();
        Texture2D from = picture;
        if (picture.width != width || picture.height != height)
        {
            if (!sized(s_cut, width, height))
            {
                rlEnableColorBlend();
                fail(*method, "the graphics card has no memory left for it");
                return picture;
            }
            BeginTextureMode(s_cut);
            draw(picture, static_cast<float>(width), static_cast<float>(height), s_cut);
            EndTextureMode();
            from = s_cut.texture;
        }
        const Texture2D original = from;
        ++s_frame;
        for (Pass &pass : s_passes)
        {
            if (!sized(pass.target, pass.window ? windowWidth : width, pass.window ? windowHeight : height))
            {
                rlEnableColorBlend();
                fail(*method, "the graphics card has no memory left for it");
                return picture;
            }
            const auto give = [&pass](const char *name, const void *value, int type) {
                if (const int at = GetShaderLocation(pass.shader, name); at >= 0)
                    SetShaderValue(pass.shader, at, value, type);
            };
            const Vector2 pictureSize{static_cast<float>(from.width), static_cast<float>(from.height)};
            const Vector2 originalSize{static_cast<float>(original.width), static_cast<float>(original.height)};
            const Vector2 outputSize{static_cast<float>(pass.target.texture.width), static_cast<float>(pass.target.texture.height)};
            BeginTextureMode(pass.target);
            ClearBackground(BLANK); // for shaders that leave pixels out (discard)
            BeginShaderMode(pass.shader);
            give("pictureSize", &pictureSize, SHADER_UNIFORM_VEC2);
            give("originalSize", &originalSize, SHADER_UNIFORM_VEC2);
            give("outputSize", &outputSize, SHADER_UNIFORM_VEC2);
            give("frame", &s_frame, SHADER_UNIFORM_INT);
            for (const Setting &setting : method->settings)
            {
                const float amount = setting.amount();
                give(setting.name.c_str(), &amount, SHADER_UNIFORM_FLOAT);
            }
            if (const int at = GetShaderLocation(pass.shader, "original"); at >= 0)
                SetShaderValueTexture(pass.shader, at, original);
            for (const Extra &extra : s_extras)
                if (const int at = GetShaderLocation(pass.shader, extra.name.c_str()); at >= 0)
                    SetShaderValueTexture(pass.shader, at, extra.texture);
            draw(from, pictureSize.x, pictureSize.y, pass.target);
            EndShaderMode();
            EndTextureMode();
            from = pass.target.texture;
        }
        rlEnableColorBlend();
        width = from.width;
        height = from.height;
        return from;
    }
}
