#include "ps2_game_br4_assets.h"

#include "runtime/gs/ps2_gs_psmct16.h"
#include "runtime/gs/ps2_gs_psmct32.h"
#include "runtime/gs/ps2_gs_psmt4.h"
#include "runtime/gs/ps2_gs_psmt8.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <unordered_map>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "stb_image.h"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace ps2_game_br4_assets
{
    namespace
    {
        uint32_t word(const Bytes &data, size_t at)
        {
            uint32_t value = 0;
            if (at + 4 <= data.size())
                std::memcpy(&value, data.data() + at, 4);
            return value;
        }
        void setWord(Bytes &data, size_t at, uint32_t value) { std::memcpy(data.data() + at, &value, 4); }

        // ---- Archives: a header, a list of names with places, then the files, each at a multiple of 16.
        constexpr size_t kHeader = 0x10, kEntry = 0x30, kName = 0x24;
        size_t aligned(size_t value) { return (value + 15) & ~size_t{15}; }

        // ---- The game's LZ. Bits, first the highest of a byte that comes when the first of them is needed:
        //   1             the next byte as it is
        //   0 0 a b       copy 2 + ab bytes (2-5) from up to 0x100 back: one byte, 0x100 - distance
        //   0 1           copy from up to 0x2000 back: 13 bits 0x2000 - distance, 3 bits length - 2, or 0:
        //                 length - 1 in one more byte, where 0 is the end
        constexpr int kNear = 0x100, kFar = 0x2000, kLongest = 256;

        class BitWriter
        {
        public:
            explicit BitWriter(Bytes &out) : m_out(out) {}
            void bit(int value)
            {
                if (m_left == 0)
                {
                    m_at = m_out.size();
                    m_out.push_back(0);
                    m_left = 8;
                }
                --m_left;
                m_out[m_at] = static_cast<uint8_t>(m_out[m_at] | (value << m_left));
            }

        private:
            Bytes &m_out;
            size_t m_at = 0;
            int m_left = 0;
        };

        // ---- Textures.
        constexpr uint32_t kTextureNative = 0x15;
        constexpr size_t kChunk = 12, kUploadHeader = 0x50; // a chunk's own header; the GIF tags before the data

        // Where the pixel (x, y) of a 4 or 8 bit texture is in the data, which is sent as if it were a smaller
        // 16 or 32 bit picture. In both a block of the texture is a block of that picture, at the same place.
        struct Layout
        {
            Layout()
            {
                std::array<int, 256> from32{};
                std::array<int, 512> from16{};
                for (uint32_t y = 0; y < 8; ++y)
                    for (uint32_t x = 0; x < 8; ++x)
                        for (uint32_t byte = 0; byte < 4; ++byte)
                            from32[(GSPSMCT32::addrPSMCT32(0, 1, x, y) + byte) & 0xFF] = static_cast<int>(y * 8 + x) * 4 + static_cast<int>(byte);
                for (uint32_t y = 0; y < 8; ++y)
                    for (uint32_t x = 0; x < 16; ++x)
                        for (uint32_t nibble = 0; nibble < 4; ++nibble)
                            from16[(GSPSMCT16::addrPSMCT16(0, 1, x, y) * 2 + nibble) & 0x1FF] = static_cast<int>(y * 16 + x) * 4 + static_cast<int>(nibble);
                for (uint32_t y = 0; y < 16; ++y)
                    for (uint32_t x = 0; x < 16; ++x)
                        eight[y * 16 + x] = from32[GSPSMT8::addrPSMT8(0, 2, x, y) & 0xFF];
                for (uint32_t y = 0; y < 16; ++y)
                    for (uint32_t x = 0; x < 32; ++x)
                        four[y * 32 + x] = from16[GSPSMT4::addrPSMT4(0, 2, x, y) & 0x1FF];
            }
            std::array<int, 256> eight{}; // byte in an 8x8 block of 32 bit pixels
            std::array<int, 512> four{};  // half byte in a 16x8 block of 16 bit pixels
        };

        // In bytes for 8 bit, in half bytes for 4 bit.
        size_t placeOf(const Texture &texture, int x, int y)
        {
            static const Layout layout;
            if (texture.uploadWidth == texture.width)
                return static_cast<size_t>(y) * texture.width + x;
            if (texture.depth == 8)
            {
                const int in = layout.eight[(y % 16) * 16 + x % 16];
                const int px = x / 16 * 8 + in / 4 % 8, py = y / 16 * 8 + in / 4 / 8;
                return (static_cast<size_t>(py) * texture.uploadWidth + px) * 4 + in % 4;
            }
            const int in = layout.four[(y % 16) * 32 + x % 32];
            const int px = x / 32 * 16 + in / 4 % 16, py = y / 16 * 8 + in / 4 / 16;
            return (static_cast<size_t>(py) * texture.uploadWidth + px) * 4 + in % 4;
        }

        // An 8 bit palette is stored with its colours 8-15 and 16-23 swapped in every 32.
        size_t paletteAt(const Texture &texture, int color)
        {
            if (texture.depth == 8)
                color = (color & 0xE7) | (color & 8) << 1 | (color & 16) >> 1;
            return texture.palette + static_cast<size_t>(color) * 4;
        }

        // The console's opaque is 128.
        uint32_t fromConsole(uint32_t color)
        {
            const uint32_t alpha = std::min<uint32_t>(color >> 24, 128);
            return (color & 0xFFFFFFu) | (alpha * 255 + 64) / 128 << 24;
        }
        uint32_t toConsole(uint32_t color) { return (color & 0xFFFFFFu) | ((color >> 24) * 128 + 127) / 255 << 24; }

        struct Counted
        {
            uint32_t color;
            uint32_t count;
        };
        int channel(uint32_t color, int which) { return static_cast<int>(color >> (which * 8) & 0xFF); }

        // At most size colours that stand for all: boxes of colours, the widest split in two until there are enough.
        std::vector<uint32_t> reduce(std::vector<Counted> all, size_t size)
        {
            struct Box
            {
                size_t from, to;
                int widest, range;
            };
            const auto box = [&all](size_t from, size_t to)
            {
                Box made{from, to, 0, -1};
                for (int which = 0; which < 4; ++which)
                {
                    int low = 255, high = 0;
                    for (size_t i = from; i < to; ++i)
                        low = std::min(low, channel(all[i].color, which)), high = std::max(high, channel(all[i].color, which));
                    if (high - low > made.range)
                        made.widest = which, made.range = high - low;
                }
                return made;
            };
            std::vector<Box> boxes{box(0, all.size())};
            while (boxes.size() < size)
            {
                const auto widest = std::max_element(boxes.begin(), boxes.end(), [](const Box &a, const Box &b) { return a.range < b.range; });
                if (widest->range <= 0)
                    break;
                const Box split = *widest;
                std::sort(all.begin() + split.from, all.begin() + split.to,
                          [&](const Counted &a, const Counted &b) { return channel(a.color, split.widest) < channel(b.color, split.widest); });
                uint64_t total = 0, seen = 0;
                for (size_t i = split.from; i < split.to; ++i)
                    total += all[i].count;
                size_t middle = split.from;
                while (middle + 1 < split.to && (middle == split.from || seen * 2 < total))
                    seen += all[middle++].count;
                *widest = box(split.from, middle);
                boxes.push_back(box(middle, split.to));
            }
            std::vector<uint32_t> palette;
            for (const Box &made : boxes)
            {
                uint64_t sum[4]{}, total = 0;
                for (size_t i = made.from; i < made.to; ++i)
                {
                    total += all[i].count;
                    for (int which = 0; which < 4; ++which)
                        sum[which] += static_cast<uint64_t>(channel(all[i].color, which)) * all[i].count;
                }
                uint32_t color = 0;
                for (int which = 0; which < 4; ++which)
                    color |= static_cast<uint32_t>((sum[which] + total / 2) / std::max<uint64_t>(total, 1)) << (which * 8);
                palette.push_back(color);
            }
            return palette;
        }

        uint32_t recolored(uint32_t color, const Recolor &how)
        {
            const float r = channel(color, 0) / 255.0f, g = channel(color, 1) / 255.0f, b = channel(color, 2) / 255.0f;
            const float high = std::max({r, g, b}), range = high - std::min({r, g, b});
            float h = 0;
            if (range > 0)
                h = high == r ? std::fmod((g - b) / range + 6.0f, 6.0f) : high == g ? (b - r) / range + 2.0f
                                                                                    : (r - g) / range + 4.0f;
            const float degrees = h * 60.0f;
            const bool chosen = how.from <= how.to ? degrees >= how.from && degrees <= how.to : degrees >= how.from || degrees <= how.to;
            if (!how.all() && (range <= 0 || !chosen))
                return color;
            h = std::fmod(h + static_cast<float>(how.hue) / 60.0f, 6.0f);
            if (h < 0)
                h += 6.0f;
            const float s = std::clamp((high > 0 ? range / high : 0) * how.saturation / 100.0f, 0.0f, 1.0f);
            const float v = std::clamp(high * how.brightness / 100.0f, 0.0f, 1.0f);
            uint32_t out = color & 0xFF000000u;
            for (int which = 0; which < 3; ++which)
            {
                const float k = std::fmod((which == 0 ? 5.0f : which == 1 ? 3.0f : 1.0f) + h, 6.0f);
                const float c = v - v * s * std::max(0.0f, std::min({k, 4.0f - k, 1.0f}));
                out |= static_cast<uint32_t>(std::lround(c * 255.0f)) << (which * 8);
            }
            return out;
        }
    }

    bool readArchive(const Bytes &fpk, Archive &archive)
    {
        archive.clear();
        const size_t count = word(fpk, 4);
        if (count == 0 || count > 4096 || kHeader + count * kEntry > fpk.size())
            return false;
        for (size_t i = 0; i < count; ++i)
        {
            const size_t at = kHeader + i * kEntry;
            const char *const name = reinterpret_cast<const char *>(fpk.data() + at);
            const size_t offset = word(fpk, at + kName), packed = word(fpk, at + kName + 4);
            if (offset > fpk.size() || packed > fpk.size() - offset)
                return false;
            PackedFile file;
            file.name.assign(name, std::find(name, name + kName, '\0'));
            file.size = word(fpk, at + kName + 8);
            file.packed.assign(fpk.begin() + offset, fpk.begin() + offset + packed);
            archive.push_back(std::move(file));
        }
        return true;
    }

    Bytes writeArchive(const Archive &archive)
    {
        size_t size = kHeader + archive.size() * kEntry;
        for (const PackedFile &file : archive)
            size = aligned(size) + file.packed.size();
        size = aligned(size);
        Bytes out(size);
        setWord(out, 4, static_cast<uint32_t>(archive.size()));
        setWord(out, 8, kHeader);
        setWord(out, 12, static_cast<uint32_t>(size));
        size_t at = kHeader + archive.size() * kEntry;
        for (size_t i = 0; i < archive.size(); ++i)
        {
            const PackedFile &file = archive[i];
            const size_t entry = kHeader + i * kEntry;
            at = aligned(at);
            std::memcpy(out.data() + entry, file.name.data(), std::min(file.name.size(), kName - 1));
            setWord(out, entry + kName, static_cast<uint32_t>(at));
            setWord(out, entry + kName + 4, static_cast<uint32_t>(file.packed.size()));
            setWord(out, entry + kName + 8, file.size);
            std::copy(file.packed.begin(), file.packed.end(), out.begin() + at);
            at += file.packed.size();
        }
        return out;
    }

    bool unpack(const PackedFile &file, Bytes &out)
    {
        const Bytes &in = file.packed;
        out.clear();
        if (in.size() == file.size)
        {
            out = in;
            return true;
        }
        out.reserve(file.size);
        size_t at = 0;
        int left = 0;
        uint8_t bits = 0;
        bool good = true;
        const auto byte = [&]() -> int
        {
            if (at < in.size())
                return in[at++];
            good = false;
            return 0;
        };
        const auto bit = [&]()
        {
            if (left == 0)
                bits = static_cast<uint8_t>(byte()), left = 8;
            return bits >> --left & 1;
        };
        while (good && out.size() <= file.size)
        {
            if (bit())
            {
                out.push_back(static_cast<uint8_t>(byte()));
                continue;
            }
            int length, distance;
            if (!bit())
            {
                length = bit() * 2;
                length += bit() + 2;
                distance = kNear - byte();
            }
            else
            {
                const int high = byte(), low = byte();
                distance = kFar - ((high << 8 | low) >> 3);
                length = (low & 7) + 2;
                if ((low & 7) == 0)
                {
                    length = byte() + 1;
                    if (length == 1)
                        break;
                }
            }
            if (distance > static_cast<int>(out.size()))
                return false;
            for (int i = 0; i < length; ++i)
                out.push_back(out[out.size() - distance]);
        }
        return good && out.size() == file.size;
    }

    void pack(PackedFile &file, const Bytes &contents)
    {
        constexpr int kHash = 1 << 15, kTries = 48;
        const int size = static_cast<int>(contents.size());
        const uint8_t *const data = contents.data();
        Bytes out;
        out.reserve(contents.size());
        BitWriter bits(out);
        std::vector<int> last(kHash, -1), before(contents.size(), -1), pairs(1 << 16, -1);
        const auto remember = [&](int at)
        {
            if (at + 1 < size)
                pairs[data[at] | data[at + 1] << 8] = at;
            if (at + 2 >= size)
                return;
            const uint32_t hash = ((data[at] | data[at + 1] << 8 | data[at + 2] << 16) * 2654435761u) >> 17;
            before[at] = last[hash];
            last[hash] = at;
        };
        for (int at = 0; at < size;)
        {
            int length = 0, distance = 0;
            if (at + 2 < size)
            {
                const uint32_t hash = ((data[at] | data[at + 1] << 8 | data[at + 2] << 16) * 2654435761u) >> 17;
                const int most = std::min(kLongest, size - at);
                int tries = kTries;
                for (int from = last[hash]; from >= 0 && at - from <= kFar && tries-- > 0; from = before[from])
                {
                    int same = 0;
                    while (same < most && data[from + same] == data[at + same])
                        ++same;
                    if (same > length)
                        length = same, distance = at - from;
                    if (same == most)
                        break;
                }
            }
            if (length < 3)
            {
                const int from = at + 1 < size ? pairs[data[at] | data[at + 1] << 8] : -1;
                length = from >= 0 && at - from <= kNear ? 2 : 0;
                distance = at - from;
            }
            if (length == 0)
            {
                bits.bit(1);
                out.push_back(data[at]);
                length = 1;
            }
            else if (length <= 5 && distance <= kNear)
            {
                bits.bit(0), bits.bit(0), bits.bit((length - 2) >> 1), bits.bit((length - 2) & 1);
                out.push_back(static_cast<uint8_t>(kNear - distance));
            }
            else
            {
                bits.bit(0), bits.bit(1);
                const int value = (kFar - distance) << 3 | (length <= 9 ? length - 2 : 0);
                out.push_back(static_cast<uint8_t>(value >> 8));
                out.push_back(static_cast<uint8_t>(value));
                if (length > 9)
                    out.push_back(static_cast<uint8_t>(length - 1));
            }
            for (int i = 0; i < length; ++i)
                remember(at++);
        }
        bits.bit(0), bits.bit(1);
        out.insert(out.end(), {0, 0, 0});
        file.size = static_cast<uint32_t>(contents.size());
        file.packed = out.size() < contents.size() ? std::move(out) : contents; // as large as it is: not packed
    }

    bool loadImage(const std::filesystem::path &path, Image &image)
    {
        std::ifstream in(path, std::ios::binary);
        const Bytes file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        int width = 0, height = 0, channels = 0;
        stbi_uc *const pixels = file.empty() ? nullptr : stbi_load_from_memory(file.data(), static_cast<int>(file.size()), &width, &height, &channels, 4);
        if (!pixels)
            return false;
        image.width = width, image.height = height;
        image.pixels.resize(static_cast<size_t>(width) * height);
        std::memcpy(image.pixels.data(), pixels, image.pixels.size() * 4);
        stbi_image_free(pixels);
        return true;
    }

    bool savePng(const std::filesystem::path &path, const Image &image)
    {
        std::ofstream out(path, std::ios::binary);
        const auto write = [](void *to, void *data, int size) { static_cast<std::ofstream *>(to)->write(static_cast<const char *>(data), size); };
        return out && stbi_write_png_to_func(write, &out, image.width, image.height, 4, image.pixels.data(), image.width * 4) && out.good();
    }

    Image resized(const Image &image, int width, int height)
    {
        if (image.width == width && image.height == height)
            return image;
        Image out{width, height, std::vector<uint32_t>(static_cast<size_t>(width) * height)};
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
            {
                // The average of what the pixel covers.
                const int x0 = x * image.width / width, x1 = std::max(x0 + 1, (x + 1) * image.width / width);
                const int y0 = y * image.height / height, y1 = std::max(y0 + 1, (y + 1) * image.height / height);
                uint32_t sum[4]{};
                for (int sy = y0; sy < y1; ++sy)
                    for (int sx = x0; sx < x1; ++sx)
                        for (int which = 0; which < 4; ++which)
                            sum[which] += static_cast<uint32_t>(channel(image.pixels[static_cast<size_t>(sy) * image.width + sx], which));
                const uint32_t count = static_cast<uint32_t>((x1 - x0) * (y1 - y0));
                uint32_t color = 0;
                for (int which = 0; which < 4; ++which)
                    color |= (sum[which] + count / 2) / count << (which * 8);
                out.pixels[static_cast<size_t>(y) * width + x] = color;
            }
        return out;
    }

    std::vector<Texture> textures(const Bytes &txd)
    {
        std::vector<Texture> found;
        const size_t end = std::min(txd.size(), kChunk + word(txd, 4));
        for (size_t at = kChunk; at + kChunk <= end; at += kChunk + word(txd, at + 4))
        {
            if (word(txd, at) != kTextureNative)
                continue;
            size_t part = at + kChunk;
            part += kChunk + word(txd, part + 4); // "PS2\0" and the filter
            Texture texture;
            for (size_t i = part + kChunk; i < part + kChunk + word(txd, part + 4) && i < end && txd[i]; ++i)
                texture.name += static_cast<char>(txd[i]);
            part += kChunk + word(txd, part + 4);
            part += kChunk + word(txd, part + 4); // the name of its mask
            const size_t info = part + 2 * kChunk;
            const size_t data = info + 64 + kChunk;
            const size_t pixelBytes = word(txd, info + 48), paletteBytes = word(txd, info + 52);
            texture.width = static_cast<int>(word(txd, info)), texture.height = static_cast<int>(word(txd, info + 4));
            texture.depth = static_cast<int>(word(txd, info + 8));
            if (!(word(txd, info + 12) & 0x20000u)) // without the tags it is not one of a fighter's
                continue;
            texture.uploadWidth = static_cast<int>(word(txd, data + 0x20)), texture.uploadHeight = static_cast<int>(word(txd, data + 0x24));
            texture.pixels = data + kUploadHeader;
            texture.palette = data + pixelBytes + kUploadHeader;

            // Only what is as expected, so that nothing is ever read or written outside.
            const auto size = [](int value) { return value >= 8 && value <= 1024 && (value & (value - 1)) == 0; };
            const size_t need = static_cast<size_t>(texture.width) * texture.height * texture.depth / 8;
            const int shrink = texture.depth == 32 ? 1 : 2;
            const bool shape = texture.uploadWidth == texture.width || texture.width == texture.uploadWidth * shrink ||
                               (texture.depth == 4 && texture.width < 32 && texture.uploadWidth == 16);
            if (!(texture.depth == 4 || texture.depth == 8 || texture.depth == 32) || !size(texture.width) || !size(texture.height) || !shape ||
                pixelBytes < kUploadHeader + need || texture.pixels + need > end ||
                (texture.depth != 32 && (paletteBytes < kUploadHeader + texture.colors() * 4u || texture.palette + texture.colors() * 4u > end)))
                continue;
            if (texture.depth != 32)
            {
                const size_t units = (pixelBytes - kUploadHeader) * (texture.depth == 4 ? 2 : 1);
                if (placeOf(texture, texture.width - 1, texture.height - 1) >= units ||
                    placeOf(texture, 0, texture.height - 1) >= units || data + pixelBytes > end)
                    continue;
                bool inside = true;
                for (int y = std::max(0, texture.height - 16); y < texture.height && inside; ++y)
                    for (int x = std::max(0, texture.width - 32); x < texture.width; ++x)
                        inside = inside && placeOf(texture, x, y) < units;
                if (!inside)
                    continue;
            }
            found.push_back(std::move(texture));
        }
        return found;
    }

    Image readTexture(const Bytes &txd, const Texture &texture)
    {
        Image image{texture.width, texture.height, {}};
        image.pixels.reserve(static_cast<size_t>(texture.width) * texture.height);
        for (int y = 0; y < texture.height; ++y)
            for (int x = 0; x < texture.width; ++x)
            {
                const size_t place = placeOf(texture, x, y);
                size_t color = texture.pixels + place * 4;
                if (texture.depth == 8)
                    color = paletteAt(texture, txd[texture.pixels + place]);
                else if (texture.depth == 4)
                    color = paletteAt(texture, txd[texture.pixels + place / 2] >> (place % 2 * 4) & 15);
                image.pixels.push_back(fromConsole(word(txd, color)));
            }
        return image;
    }

    void writeTexture(Bytes &txd, const Texture &texture, const Image &image)
    {
        if (image.width != texture.width || image.height != texture.height)
            return;
        std::unordered_map<uint32_t, uint32_t> counts;
        for (const uint32_t pixel : image.pixels)
            ++counts[toConsole(pixel)];
        std::unordered_map<uint32_t, int> number;
        if (texture.depth != 32)
        {
            std::vector<Counted> all;
            for (const auto &[color, count] : counts)
                all.push_back({color, count});
            std::sort(all.begin(), all.end(), [](const Counted &a, const Counted &b) { return a.color < b.color; });
            std::vector<uint32_t> palette;
            if (all.size() <= static_cast<size_t>(texture.colors()))
                for (const Counted &one : all)
                    palette.push_back(one.color);
            else
                palette = reduce(all, static_cast<size_t>(texture.colors()));
            for (const Counted &one : all)
            {
                int best = 0, nearest = INT32_MAX;
                for (size_t i = 0; i < palette.size() && nearest > 0; ++i)
                {
                    int away = 0;
                    for (int which = 0; which < 4; ++which)
                    {
                        const int by = channel(one.color, which) - channel(palette[i], which);
                        away += by * by;
                    }
                    if (away < nearest)
                        nearest = away, best = static_cast<int>(i);
                }
                number[one.color] = best;
            }
            palette.resize(static_cast<size_t>(texture.colors()), palette.empty() ? 0 : palette.back());
            for (int i = 0; i < texture.colors(); ++i)
                setWord(txd, paletteAt(texture, i), palette[static_cast<size_t>(i)]);
        }
        for (int y = 0; y < texture.height; ++y)
            for (int x = 0; x < texture.width; ++x)
            {
                const uint32_t color = toConsole(image.pixels[static_cast<size_t>(y) * image.width + x]);
                const size_t place = placeOf(texture, x, y);
                if (texture.depth == 32)
                    setWord(txd, texture.pixels + place * 4, color);
                else if (texture.depth == 8)
                    txd[texture.pixels + place] = static_cast<uint8_t>(number[color]);
                else
                {
                    uint8_t &two = txd[texture.pixels + place / 2];
                    two = static_cast<uint8_t>(place % 2 ? (two & 0x0F) | number[color] << 4 : (two & 0xF0) | number[color]);
                }
            }
    }

    Bytes emptyTextures(const Bytes &like)
    {
        const size_t info = 2 * kChunk + word(like, kChunk + 4); // where the textures start
        if (like.size() < info || info < 2 * kChunk + 4)
            return {};
        Bytes txd(like.begin(), like.begin() + info);
        setWord(txd, 2 * kChunk, word(txd, 2 * kChunk) & 0xFFFF0000u); // their number
        txd.resize(info + kChunk); // the part that every one ends with, here empty
        setWord(txd, info, 3), setWord(txd, info + 8, word(like, 8));
        setWord(txd, 4, static_cast<uint32_t>(txd.size() - kChunk));
        return txd;
    }

    bool addTexture(Bytes &txd, const Bytes &from, const std::string &like, const std::string &name, const Image &image)
    {
        const auto named = [](const Bytes &where, const std::string &wanted)
        {
            const std::vector<Texture> all = textures(where);
            const auto found = std::find_if(all.begin(), all.end(), [&](const Texture &one) { return one.name == wanted; });
            return found == all.end() ? Texture{} : *found;
        };
        const Texture pattern = named(from, like);
        if (pattern.width == 0 || image.width != pattern.width || image.height != pattern.height || name.empty() || named(txd, name).width != 0)
            return false;
        size_t start = 0, size = 0;
        for (size_t at = kChunk; at + kChunk <= from.size() && at < pattern.pixels; at += size)
            start = at, size = kChunk + word(from, at + 4);
        size_t place = 2 * kChunk + word(txd, kChunk + 4); // after the last one there
        while (place + kChunk <= txd.size() && word(txd, place) == kTextureNative)
            place += kChunk + word(txd, place + 4);
        if (start == 0 || start + size > from.size() || word(from, start) != kTextureNative || place > txd.size())
            return false;

        // The same parts, but for the name.
        const size_t oldName = start + kChunk + kChunk + word(from, start + kChunk + 4);
        const size_t afterName = oldName + kChunk + word(from, oldName + 4);
        Bytes text(name.begin(), name.end());
        text.resize((text.size() + 4) & ~size_t{3});
        Bytes made(from.begin() + start, from.begin() + oldName + kChunk);
        made.insert(made.end(), text.begin(), text.end());
        made.insert(made.end(), from.begin() + afterName, from.begin() + start + size);
        setWord(made, 4, static_cast<uint32_t>(made.size() - kChunk));
        setWord(made, oldName - start + 4, static_cast<uint32_t>(text.size()));
        txd.insert(txd.begin() + place, made.begin(), made.end());
        setWord(txd, 4, static_cast<uint32_t>(word(txd, 4) + made.size()));
        const uint32_t count = word(txd, 2 * kChunk); // in the lower half
        setWord(txd, 2 * kChunk, (count & 0xFFFF0000u) | ((count + 1) & 0xFFFFu));
        const Texture added = named(txd, name);
        if (added.width == 0)
            return false;
        writeTexture(txd, added, image);
        return true;
    }

    void recolorTexture(Bytes &txd, const Texture &texture, const Recolor &how)
    {
        const size_t count = texture.depth == 32 ? static_cast<size_t>(texture.width) * texture.height : static_cast<size_t>(texture.colors());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t at = (texture.depth == 32 ? texture.pixels : texture.palette) + i * 4;
            setWord(txd, at, recolored(word(txd, at), how));
        }
    }
}
