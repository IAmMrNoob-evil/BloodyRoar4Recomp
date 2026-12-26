#include "ps2_game_br4_pictures.h"
#include "ps2_game_br4_script.h"
#include "ps2x_mod_api.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <mutex>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;

namespace ps2_game_br4_pictures
{
    namespace
    {
        constexpr const char *kFile = "FPACK/GAME/0001.FPK";
        constexpr uint32_t kDictionary = 2; // of the 16 for loaded .txd files; the screen itself has 0 and 1
        constexpr size_t kPerFile = 4;

        struct Picture
        {
            int id;
            size_t layer;
            Kind kind;
            fs::path file;       // or else
            std::string texture; // the game's picture this is, in these colours
            std::vector<assets::Recolor> colors;
        };
        std::mutex s_lock;
        std::vector<Picture> s_pictures;
        std::vector<int> s_shown; // the ids in the file the game got last; the first has the number kFirst
        std::shared_ptr<const Bytes> s_made;
        uint64_t s_stamp = 0;
        int s_nextId = 1;

        std::string nameOf(size_t place) { return "mod" + std::to_string(kFirst + place); }
        std::string fileOf(size_t place, const char *end) { return "mod" + std::to_string(place / kPerFile) + end; }

        // One of the game's textures of the same shape, which a new one is a copy of.
        const char *patternOf(Kind kind)
        {
            return kind == Kind::Small ? "csel_cur.png" : kind == Kind::Big ? "csel_fnag.png" : kind == Kind::Stage ? "csel_stg01.png" : "nag.png";
        }

        // For the log: the whole path, as it also says which mod it is from.
        std::string where(const Picture &picture)
        {
            if (!picture.texture.empty())
                return picture.texture;
            const auto text = picture.file.lexically_normal().u8string();
            return std::string(text.begin(), text.end());
        }

        uint64_t stampOf(const std::vector<Picture> &pictures)
        {
            uint64_t stamp = 1469598103934665603ull;
            const auto mix = [&](uint64_t value) { stamp = (stamp ^ value) * 1099511628211ull; };
            for (const Picture &one : pictures)
            {
                std::error_code ec;
                const auto time = fs::last_write_time(one.file, ec);
                mix(static_cast<uint64_t>(one.id));
                mix(ec ? 0 : static_cast<uint64_t>(time.time_since_epoch().count())); // the colours go with the id
            }
            return stamp;
        }

        // In the top left corner of a texture, its edges repeated so that nothing else shows at them.
        assets::Image framed(const assets::Image &image, int width, int height)
        {
            if (image.width == width && image.height == height)
                return image;
            assets::Image out{width, height, std::vector<uint32_t>(static_cast<size_t>(width) * height)};
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                    out.pixels[static_cast<size_t>(y) * width + x] =
                        image.pixels[static_cast<size_t>(std::min(y, image.height - 1)) * image.width + std::min(x, image.width - 1)];
            return out;
        }

        // The archive of the screen, and its textures.
        bool open(const Read &read, assets::Archive &archive, Bytes &txd)
        {
            Bytes disc;
            return read(kFile, disc) && assets::readArchive(disc, archive) && !archive.empty() && assets::unpack(archive[0], txd);
        }

        // A picture's texture put in txd, under the name of its place.
        bool addTo(Bytes &txd, const Bytes &game, const Picture &one, const std::string &name, const Size &to, const Size &whole, const Log &log)
        {
            assets::Image image;
            if (!one.texture.empty())
            {
                for (const assets::Texture &texture : assets::textures(game))
                    if (texture.name == one.texture)
                        image = assets::readTexture(game, texture);
                if (!image.width || !assets::addTexture(txd, game, one.texture, name, image))
                {
                    log("character select has no picture " + one.texture);
                    return false;
                }
                for (const assets::Recolor &how : one.colors)
                    assets::recolorTexture(txd, assets::textures(txd).back(), how);
                return true;
            }
            if (!assets::loadImage(one.file, image))
                log("cannot read " + where(one));
            else if (assets::addTexture(txd, game, patternOf(one.kind), name, framed(assets::resized(image, to.width, to.height), whole.width, whole.height)))
                return true;
            else
                log("character select has no texture to make " + where(one) + " from");
            return false;
        }

        const char *bigOf(int fighter)
        {
            struct Entry
            {
                int fighter;
                const char *texture;
            };
            static constexpr std::array<Entry, 18> kBig{{{PS2X_FIGHTER_NAGI, "csel_fnag.png"},
                                                         {PS2X_FIGHTER_YUGO, "csel_fyug.png"},
                                                         {PS2X_FIGHTER_BAKURYU, "csel_fbak.png"},
                                                         {PS2X_FIGHTER_GADO, "csel_fgad2.png"},
                                                         {PS2X_FIGHTER_SHENLONG, "csel_fshe.png"},
                                                         {PS2X_FIGHTER_STUN, "csel_fstu.png"},
                                                         {PS2X_FIGHTER_URIKO, "csel_fuli.png"},
                                                         {PS2X_FIGHTER_ALICE, "csel_fali.png"},
                                                         {PS2X_FIGHTER_XION, "csel_fxio.png"},
                                                         {PS2X_FIGHTER_RYOHO_MANA, "csel_frma.png"},
                                                         {PS2X_FIGHTER_BUSUZIMA, "csel_fbus.png"},
                                                         {PS2X_FIGHTER_LONG, "csel_flon.png"},
                                                         {PS2X_FIGHTER_SHINA, "csel_fmar.png"},
                                                         {PS2X_FIGHTER_RYOHO_DRAGON, "csel_fdra.png"},
                                                         {PS2X_FIGHTER_URANUS, "csel_fura.png"},
                                                         {PS2X_FIGHTER_KOHRYU, "csel_fkou.png"},
                                                         {PS2X_FIGHTER_JENNY, "csel_fjen.png"},
                                                         {PS2X_FIGHTER_REIJI, "csel_frei.png"}}};
            for (const Entry &entry : kBig)
                if (entry.fighter == fighter)
                    return entry.texture;
            return nullptr;
        }
    }

    int add(size_t layer, Kind kind, const fs::path &file)
    {
        {
            std::lock_guard<std::mutex> lock(s_lock);
            for (const Picture &one : s_pictures)
                if (one.layer == layer && one.kind == kind && one.file == file)
                    return one.id;
        }
        assets::Image image;
        if (!assets::loadImage(file, image))
            return 0;
        std::lock_guard<std::mutex> lock(s_lock);
        if (s_pictures.size() >= static_cast<size_t>(kEnd - kFirst))
            return 0;
        s_pictures.push_back({s_nextId++, layer, kind, file, {}, {}});
        return s_pictures.back().id;
    }

    int add(size_t layer, Kind kind, const std::string &texture, const std::vector<assets::Recolor> &colors)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        for (const Picture &one : s_pictures)
            if (one.layer == layer && one.kind == kind && one.texture == texture && one.colors == colors)
                return one.id;
        if (s_pictures.size() >= static_cast<size_t>(kEnd - kFirst))
            return 0;
        s_pictures.push_back({s_nextId++, layer, kind, {}, texture, colors});
        return s_pictures.back().id;
    }

    void drop(int picture)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_pictures.erase(std::remove_if(s_pictures.begin(), s_pictures.end(), [picture](const Picture &one) { return one.id == picture; }), s_pictures.end());
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_pictures.erase(std::remove_if(s_pictures.begin(), s_pictures.end(), [&](const Picture &one) { return one.layer == layer; }), s_pictures.end());
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_pictures.clear();
        s_shown.clear();
        s_made.reset();
        s_stamp = 0;
    }

    fs::path pathOf(int picture)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const auto found = std::find_if(s_pictures.begin(), s_pictures.end(), [picture](const Picture &one) { return one.id == picture; });
        return found == s_pictures.end() ? fs::path() : found->file;
    }

    void freeNumbers(uint8_t *ram, uint32_t ramSize)
    {
        const ps2_game_br4_script::Memory memory{ram, ramSize};
        // Each number: how its picture came there (1: from a .txd file), ..., the picture (0: free), ...
        constexpr uint32_t kTable = 0x00403080u, kSize = 0x1Cu, kNumbers = 512, kUsed = 0x00406880u;
        if (!memory.fits(kTable, kUsed + 4 - kTable))
            return;
        uint32_t used = 0;
        for (uint32_t i = 0; i < kNumbers; ++i)
        {
            const uint32_t at = kTable + i * kSize;
            if (memory.get(at) != 1)
                continue;
            if (i >= static_cast<uint32_t>(kFirst))
                std::memset(ram + at, 0, kSize);
            else if (memory.get(at + 8) == 0)
                memory.put(at, 0); // freed before: not to be counted again
            else
                ++used;
        }
        memory.put(kUsed, used);
    }

    int number(int picture)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const auto found = std::find(s_shown.begin(), s_shown.end(), picture);
        return picture <= 0 || found == s_shown.end() ? 0 : kFirst + static_cast<int>(found - s_shown.begin());
    }

    std::vector<uint32_t> loading()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        ps2_game_br4_script::Code code;
        for (size_t i = 0; i < s_shown.size(); ++i)
        {
            if (i % kPerFile == 0)
            {
                code({ps2_game_br4_script::kLoadPictures, kDictionary});
                code.name(fileOf(i, ".txd"), 3); // 8 to 10 letters
            }
            code({ps2_game_br4_script::kNumberPicture, kDictionary, static_cast<uint32_t>(kFirst + i)});
            code.name(nameOf(i), 2); // 6
        }
        return code.words;
    }

    std::shared_ptr<const Bytes> file(const std::string &name, const std::vector<int> &used, const Read &read, const Log &log)
    {
        const std::string wanted = kFile;
        if (name.size() != wanted.size() || !std::equal(name.begin(), name.end(), wanted.begin(), [](char a, char b)
                                                        { return std::toupper(static_cast<unsigned char>(a)) == b; }))
            return nullptr;
        std::vector<Picture> pictures;
        uint64_t stamp = 0;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            for (const int id : used)
                for (const Picture &one : s_pictures)
                    if (one.id == id && std::none_of(pictures.begin(), pictures.end(), [id](const Picture &other) { return other.id == id; }))
                        pictures.push_back(one);
            stamp = stampOf(pictures);
            if (pictures.empty())
            {
                s_shown.clear();
                s_made.reset();
                return nullptr;
            }
            if (s_made && s_stamp == stamp)
                return s_made;
        }
        assets::Archive archive;
        Bytes game, txd;
        std::vector<int> shown;
        size_t taken = 0;
        const bool opened = open(read, archive, game);
        const auto close = [&]()
        {
            assets::PackedFile packed;
            packed.name = "game/" + fileOf(shown.size() - 1, "_ps2.txd");
            assets::pack(packed, txd);
            archive.push_back(std::move(packed));
            txd.clear();
        };
        for (const Picture &one : pictures)
        {
            const Size to = size(one.kind);
            const Size whole = one.kind == Kind::Small ? Size{256, 128} : one.kind == Kind::Stage ? Size{256, 256} : to;
            const size_t needs = static_cast<size_t>(whole.width) * whole.height + 1024; // with its colours
            if (!opened)
                break;
            if (taken + needs > kRoom)
            {
                log("no room for " + where(one) + ": the pictures of all mods together are too many for character select");
                continue;
            }
            if (txd.empty())
                txd = assets::emptyTextures(game);
            if (addTo(txd, game, one, nameOf(shown.size()), to, whole, log))
            {
                shown.push_back(one.id);
                taken += needs;
                if (shown.size() % kPerFile == 0)
                    close();
            }
        }
        std::shared_ptr<const Bytes> contents;
        if (shown.size() % kPerFile != 0)
            close();
        if (!shown.empty())
            contents = std::make_shared<const Bytes>(assets::writeArchive(archive));
        std::lock_guard<std::mutex> lock(s_lock);
        s_shown = std::move(shown);
        s_made = contents;
        s_stamp = stamp;
        return contents;
    }

    bool original(int fighter, const Read &read, assets::Image &image)
    {
        const char *const wanted = bigOf(fighter);
        return wanted && original(std::string(wanted), read, image);
    }

    bool original(const std::string &wanted, const Read &read, assets::Image &image)
    {
        assets::Archive archive;
        Bytes txd;
        if (!open(read, archive, txd))
            return false;
        for (const assets::Texture &texture : assets::textures(txd))
            if (texture.name == wanted)
            {
                image = assets::readTexture(txd, texture);
                return true;
            }
        return false;
    }
}
