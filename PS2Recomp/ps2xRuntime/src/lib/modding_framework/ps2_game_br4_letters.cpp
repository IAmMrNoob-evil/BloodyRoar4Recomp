#include "ps2_game_br4_letters.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace ps2_game_br4_letters
{
    namespace
    {
        using ps2_game_br4_assets::Image;

        // Where the letters are in the game's picture of all names (name.png, 128x256), without their outline.
        struct Box
        {
            char letter;
            int x, y, width;
        };
        constexpr Box kBoxes[] = {
            {'&', 2, 182, 12}, {'A', 3, 14, 12}, {'B', 3, 56, 12}, {'C', 36, 14, 12}, {'D', 30, 112, 12}, {'E', 50, 14, 11},
            {'G', 32, 0, 12}, {'H', 17, 224, 12}, {'I', 86, 0, 3}, {'J', 4, 70, 8}, {'K', 30, 84, 12}, {'L', 17, 14, 11},
            {'M', 3, 42, 12}, {'N', 105, 0, 12}, {'O', 46, 0, 12}, {'R', 30, 42, 12}, {'S', 30, 56, 12}, {'T', 16, 126, 12},
            {'U', 17, 0, 12}, {'V', 44, 42, 12}, {'X', 73, 0, 12}, {'Y', 4, 0, 12}, {'Z', 57, 56, 12},
        };

        // Those no fighter's name has, drawn here: twelve rows each.
        struct Shape
        {
            char letter;
            int width;
            const char *rows;
        };
        constexpr Shape kShapes[] = {
            {'!', 3, "############"
                     "############"
                     "...#########"},
            {'\'', 3, "#########.##"
                     "............"
                     "............"},
            {'-', 6, "........................"
                     "......############......"
                     "........................"},
            {'.', 3, "............"
                     "............"
                     "...#########"},
            {'0', 10, "..######...###..###.###....######....###"
                     "###....######....######....######....###"
                     "###....######....###.###..###...######.."},
            {'1', 5, "..###.#########..###"
                     "..###..###..###..###"
                     "..###..###..###..###"},
            {'2', 10, ".########.###....###.......###.......###"
                     "......####...######..######...####......"
                     "###.......###.......####......##########"},
            {'3', 10, ".########.###....###.......###.......###"
                     "......####...######.......####.......###"
                     ".......###.......######....###.########."},
            {'4', 10, "....######...##.####..##..####.##...####"
                     "###...#######...##############......####"
                     "......####......####......####......####"},
            {'5', 10, "#############.......###.......###......."
                     "#########.......####.......###.......###"
                     ".......###.......######....###.########."},
            {'6', 10, "..#######..###......###.......###......."
                     "########..####..###.###....######....###"
                     "###....######....###.###..###...######.."},
            {'7', 10, "##########.......###......####......###."
                     ".....####......###......####......###..."
                     "...####......###.......###.......###...."},
            {'8', 10, ".########.###....######....######....###"
                     ".###..###...######...###..###.###....###"
                     "###....######....######....###.########."},
            {'9', 10, "..######...###..###.###....######....###"
                     "###....###.###..####..########.......###"
                     ".......###.......###......###..#######.."},
            {'F', 11, ".##############.......###........###........"
                     "###........#########..###........###........"
                     "###........###........###........###........"},
            {'P', 12, "##########..####...####.####....###.####....###."
                     "####...####.#########...####........####........"
                     "####........####........####........####........"},
            {'Q', 12, "..########...###....###.###......######......###"
                     "###......######......######......######......###"
                     "###..##..######...##.###.###...####...#######.##"},
            {'W', 12, "###..###.######..###.######..###.######..###.###"
                     "###..###.######..###.######..###.######..###.###"
                     "###..###.######..###.######.####.###.#########.."},
        };

        // The game's look: white that gets darker downwards, an outline, and a red glow behind the lower half.
        constexpr uint32_t kFill[12] = {0xFFFAF9FAu, 0xFFFAF9FAu, 0xFFFAF9FAu, 0xFFFAF9FAu,
                                        0xFFFAF9FAu, 0xFFE9E0E3u, 0xFFE9E0E3u, 0xFFE9E0E3u,
                                        0xFFD7C7CCu, 0xFFD7C7CCu, 0xFFC9B2B8u, 0xFFB99BA2u};
        constexpr uint32_t kGlow[kHeight] = {0, 0, 0, 0, 0, 0, 0x3B04048Cu, 0x3B04048Cu, 0x9D02038Du, 0x9D02038Du,
                                             0xF70E0987u, 0xF70E0987u, 0xF70E0987u, 0xF70E0987u};
        uint32_t outline(int y, bool corner)
        {
            if (corner)
                return y < 6 ? 0x397F4451u : y < 10 ? 0x973C2171u : 0xFD3E2270u;
            return y < 1 ? 0xB17F4452u : y < 7 ? 0xEB885363u : 0xDF663961u;
        }

        constexpr int kSpace = 5, kEdge = 2;

        Image glow(int width)
        {
            Image image{width, kHeight, {}};
            for (const uint32_t color : kGlow)
                image.pixels.insert(image.pixels.end(), static_cast<size_t>(width), color);
            return image;
        }

        // A letter with its outline.
        Image letter(const Image &names, char which)
        {
            for (const Box &box : kBoxes)
                if (box.letter == which && names.width == 128 && names.height == 256)
                {
                    Image image = glow(box.width + 2);
                    for (int y = 0; y < kHeight; ++y)
                        for (int x = 0; x < image.width; ++x)
                            if (box.x + x - 1 < names.width)
                                image.pixels[static_cast<size_t>(y) * image.width + x] = names.pixels[static_cast<size_t>(box.y + y) * names.width + box.x + x - 1];
                    return image;
                }
            for (const Shape &shape : kShapes)
                if (shape.letter == which)
                {
                    Image image = glow(shape.width + 2);
                    const auto solid = [&](int x, int y)
                    { return x >= 1 && x <= shape.width && y >= 1 && y <= 12 && shape.rows[(y - 1) * shape.width + x - 1] == '#'; };
                    for (int y = 0; y < kHeight; ++y)
                        for (int x = 0; x < image.width; ++x)
                        {
                            uint32_t &pixel = image.pixels[static_cast<size_t>(y) * image.width + x];
                            if (solid(x, y))
                                pixel = kFill[y - 1];
                            else if (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1))
                                pixel = outline(y, false);
                            else if (solid(x - 1, y - 1) || solid(x + 1, y - 1) || solid(x - 1, y + 1) || solid(x + 1, y + 1))
                                pixel = outline(y, true);
                        }
                    return image;
                }
            return glow(kSpace);
        }
    }

    Image draw(const Image &names, const std::string &text, int most)
    {
        std::vector<Image> parts{glow(kEdge)};
        for (const char c : text)
            parts.push_back(letter(names, static_cast<char>(std::toupper(static_cast<unsigned char>(c)))));
        parts.push_back(glow(kEdge));
        Image image{0, kHeight, {}};
        for (const Image &part : parts)
            image.width += part.width;
        for (int y = 0; y < kHeight; ++y)
            for (const Image &part : parts)
                image.pixels.insert(image.pixels.end(), part.pixels.begin() + static_cast<size_t>(y) * part.width, part.pixels.begin() + static_cast<size_t>(y + 1) * part.width);
        return image.width > most ? ps2_game_br4_assets::resized(image, most, kHeight) : image;
    }
}
