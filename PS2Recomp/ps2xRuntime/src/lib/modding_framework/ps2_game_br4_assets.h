#ifndef PS2_GAME_BR4_ASSETS_H
#define PS2_GAME_BR4_ASSETS_H

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Bloody Roar 4's files: its .FPK archives, the textures in the .txd files inside them, and pictures on
// the PC. Reading and writing only; what mods change in them is in ps2_game_br4_costumes.
namespace ps2_game_br4_assets
{
    using Bytes = std::vector<uint8_t>;

    // One file in an archive, still packed (the game's own LZ).
    struct PackedFile
    {
        std::string name; // "chr/nag/0000_ps2.txd"
        Bytes packed;
        uint32_t size = 0; // unpacked
    };
    using Archive = std::vector<PackedFile>;

    bool readArchive(const Bytes &fpk, Archive &archive);
    Bytes writeArchive(const Archive &archive);
    bool unpack(const PackedFile &file, Bytes &out);
    void pack(PackedFile &file, const Bytes &contents);

    // A picture: 0xAABBGGRR, rows from the top, alpha 255 = opaque.
    struct Image
    {
        int width = 0, height = 0;
        std::vector<uint32_t> pixels;
    };
    bool loadImage(const std::filesystem::path &path, Image &image); // PNG, TGA, BMP, JPG
    bool savePng(const std::filesystem::path &path, const Image &image);
    Image resized(const Image &image, int width, int height);

    // A texture in a .txd: where its parts are in the file. Changes keep its size and its number of colours.
    struct Texture
    {
        std::string name;
        int width = 0, height = 0;
        int depth = 0;                         // bits: 4 or 8 with a palette, or 32
        int uploadWidth = 0, uploadHeight = 0; // the shape it is sent to the console's video memory in
        size_t pixels = 0, palette = 0;        // offsets in the file
        int colors() const { return depth == 32 ? 0 : 1 << depth; }
    };
    std::vector<Texture> textures(const Bytes &txd);
    Image readTexture(const Bytes &txd, const Texture &texture);
    // The image must have the texture's size. More colours than the palette holds are reduced.
    void writeTexture(Bytes &txd, const Texture &texture, const Image &image);
    // A .txd with no textures in it, for the same version of the game's library as another one.
    Bytes emptyTextures(const Bytes &like);
    // One more texture: a copy of the one called like in another .txd, with a new name and picture (of its size).
    bool addTexture(Bytes &txd, const Bytes &from, const std::string &like, const std::string &name, const Image &image);

    struct Recolor
    {
        int hue = 0;                          // degrees to turn by
        int saturation = 100, brightness = 100; // percent
        int from = 0, to = 360;               // only colours with these hues (330 to 10: the reds); 0 to 360: all
        bool all() const { return from <= 0 && to >= 360; }
        bool operator==(const Recolor &) const = default;
    };
    void recolorTexture(Bytes &txd, const Texture &texture, const Recolor &how);
}

#endif
