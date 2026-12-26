#include "ps2_game_br4_changes.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;

namespace ps2_game_br4_changes
{
    namespace
    {
        bool matches(const char *pattern, const char *text)
        {
            for (; *pattern; ++pattern, ++text)
            {
                if (*pattern == '*')
                {
                    do
                        if (matches(pattern + 1, text))
                            return true;
                    while (*text++);
                    return false;
                }
                if (*pattern != *text)
                    return false;
            }
            return !*text;
        }

        bool readFile(const fs::path &path, Bytes &out)
        {
            std::ifstream in(path, std::ios::binary);
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return !out.empty();
        }

        void changeTextures(Bytes &txd, const std::string &folder, const Changes &changes, std::set<const Change *> &used, const Log &log)
        {
            const auto textures = assets::textures(txd);
            for (const Change &one : changes)
            {
                if (one.kind == Change::File)
                    continue;
                assets::Image image;
                bool loaded = false;
                for (const assets::Texture &texture : textures)
                {
                    if (!isFor(one, folder, texture.name))
                        continue;
                    used.insert(&one);
                    if (one.kind == Change::Recolor)
                    {
                        assets::recolorTexture(txd, texture, one.recolor);
                        continue;
                    }
                    if (!loaded && !assets::loadImage(one.file, image))
                    {
                        log("could not read the picture " + utf8(one.file));
                        break;
                    }
                    loaded = true;
                    assets::writeTexture(txd, texture, assets::resized(image, texture.width, texture.height));
                }
            }
        }
    }

    std::string lower(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    std::string upper(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return text;
    }

    std::string trimmed(const std::string &text)
    {
        const size_t a = text.find_first_not_of(" \t\r"), b = text.find_last_not_of(" \t\r");
        return a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
    }

    std::string utf8(const fs::path &path)
    {
        const auto text = path.u8string();
        return std::string(text.begin(), text.end());
    }

    std::string leaf(const std::string &name) { return name.substr(name.find_last_of('/') + 1); }

    std::string extensionOf(const std::string &name)
    {
        const size_t dot = name.find_last_of('.');
        return dot == std::string::npos ? std::string() : lower(name.substr(dot + 1));
    }

    bool put(Changes &all, Change made)
    {
        if (made.target.empty())
            return false;
        made.target = lower(made.target);
        all.erase(std::remove_if(all.begin(), all.end(), [&](const Change &one)
                                 { return one.layer == made.layer && one.owner == made.owner && one.kind == made.kind && one.target == made.target &&
                                          one.recolor.from == made.recolor.from && one.recolor.to == made.recolor.to; }),
                  all.end());
        const auto place = std::upper_bound(all.begin(), all.end(), made, [](const Change &a, const Change &b) { return a.layer < b.layer; });
        all.insert(place, std::move(made));
        return true;
    }

    Changes of(const Changes &all, int owner)
    {
        Changes found;
        std::copy_if(all.begin(), all.end(), std::back_inserter(found), [owner](const Change &one) { return one.owner == owner; });
        return found;
    }

    uint64_t stampOf(const Changes &changes, uint64_t revision)
    {
        uint64_t stamp = revision;
        for (const Change &one : changes)
            if (!one.file.empty())
            {
                std::error_code ec;
                const auto time = fs::last_write_time(one.file, ec);
                stamp = stamp * 1099511628211ull + (ec ? 0 : static_cast<uint64_t>(time.time_since_epoch().count()));
            }
        return stamp;
    }

    bool isFor(const Change &one, const std::string &folder, const std::string &name)
    {
        const size_t slash = one.target.find('/');
        if (slash != std::string::npos && one.target.compare(0, slash, folder) != 0)
            return false;
        return matches(one.target.c_str() + (slash == std::string::npos ? 0 : slash + 1), lower(name).c_str());
    }

    bool contentsOf(const Change &one, Bytes &out)
    {
        if (!one.contents)
            return readFile(one.file, out);
        out = *one.contents;
        return true;
    }

    void apply(assets::Archive &archive, const std::string &folder, const Changes &changes, std::set<const Change *> &used, const Log &log)
    {
        for (assets::PackedFile &packed : archive)
        {
            const std::string name = leaf(packed.name);
            for (const Change &one : changes)
            {
                Bytes contents;
                if (one.kind != Change::File || !isFor(one, folder, name))
                    continue;
                used.insert(&one);
                if (contentsOf(one, contents))
                    assets::pack(packed, contents);
                else
                    log("could not read " + utf8(one.file));
            }
            Bytes txd;
            if (extensionOf(name) == "txd" && assets::unpack(packed, txd))
            {
                const Bytes before = txd;
                changeTextures(txd, folder, changes, used, log);
                if (txd != before)
                    assets::pack(packed, txd);
            }
        }
    }

    int exportTextures(const assets::Archive &archive, const fs::path &folder)
    {
        int written = 0;
        std::error_code ec;
        fs::create_directories(folder, ec);
        for (const assets::PackedFile &packed : archive)
        {
            Bytes txd;
            if (extensionOf(packed.name) != "txd" || !assets::unpack(packed, txd))
                continue;
            for (const assets::Texture &texture : assets::textures(txd))
            {
                const fs::path png = folder / (texture.name + ".png");
                if (!fs::exists(png, ec) && assets::savePng(png, assets::readTexture(txd, texture)))
                    ++written;
            }
        }
        return written;
    }

    std::vector<fs::path> foldersWith(const fs::path &folder, const std::string &file)
    {
        std::vector<fs::path> found;
        std::error_code ec;
        for (const auto &entry : fs::directory_iterator(folder, ec))
            if (entry.is_directory(ec) && fs::is_regular_file(entry.path() / file, ec))
                found.push_back(entry.path());
        std::sort(found.begin(), found.end());
        return found;
    }

    std::vector<fs::path> filesIn(const fs::path &folder)
    {
        std::vector<fs::path> found;
        std::error_code ec;
        for (const auto &entry : fs::directory_iterator(folder, ec))
            found.push_back(entry.path());
        std::sort(found.begin(), found.end());
        return found;
    }

    std::vector<std::pair<std::string, std::string>> readIni(const fs::path &file)
    {
        std::vector<std::pair<std::string, std::string>> out;
        std::ifstream in(file);
        std::string line;
        while (std::getline(in, line))
        {
            line = trimmed(line);
            const size_t equals = line.find('=');
            if (!line.empty() && line[0] != '#' && line[0] != ';' && equals != std::string::npos)
                out.emplace_back(trimmed(line.substr(0, equals)), trimmed(line.substr(equals + 1)));
        }
        return out;
    }

    bool readRecolor(const std::string &value, assets::Recolor &how)
    {
        return std::sscanf(value.c_str(), "%d %d %d %d-%d", &how.hue, &how.saturation, &how.brightness, &how.from, &how.to) >= 1;
    }

    bool isPicture(const fs::path &file)
    {
        const std::string extension = extensionOf(utf8(file.filename()));
        return extension == "png" || extension == "tga" || extension == "bmp";
    }
}
