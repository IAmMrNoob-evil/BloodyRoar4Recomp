#include "ps2_game_br4_files.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <vector>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;

namespace ps2_game_br4_files
{
    namespace
    {
        using namespace ps2_game_br4_changes;

        struct Entry
        {
            size_t layer;
            std::string name; // "chr/nag/0000.mot"
            fs::path file;
            // For a picture, "chr/nag/mune.png" or "chr/nag/0000_ps2/mune.png": the texture it is for, and the .txd
            // files it goes into (none: all in the folder that have that texture).
            std::string folder{}, texture{};
            std::set<std::string> txds{};
        };
        struct Made
        {
            uint64_t stamp;
            std::shared_ptr<const Bytes> contents; // null: nothing in it is changed
        };
        constexpr const char *kScripts = "fpack/seq0000.fpk"; // most scripts, of any folder

        std::mutex s_lock;
        std::vector<Entry> s_entries; // in the order of the mods
        std::map<std::string, Made> s_made;
        std::map<std::string, std::set<std::string>> s_names; // what the archives of a folder hold
        std::map<std::string, std::map<std::string, std::set<std::string>>> s_textures; // folder, .txd, its textures
        uint64_t s_revision = 1;

        std::string folderOf(const std::string &name)
        {
            const size_t slash = name.find_last_of('/');
            return slash == std::string::npos ? std::string() : name.substr(0, slash);
        }
        bool isScript(const std::string &name) { return extensionOf(name) == "seq"; }

        bool load(const fs::path &path, Bytes &out)
        {
            std::ifstream in(path, std::ios::binary);
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return !out.empty();
        }

        // The names in an archive, or in all archives of a folder.
        const std::set<std::string> &namesIn(const std::string &where, const fs::path &root)
        {
            const auto [found, made] = s_names.try_emplace(where);
            if (!made)
                return found->second;
            const fs::path at = root / upper(where);
            for (const fs::path &one : extensionOf(where) == "fpk" ? std::vector<fs::path>{at} : filesIn(at))
            {
                Bytes contents;
                assets::Archive archive;
                if (extensionOf(utf8(one.filename())) == "fpk" && load(one, contents) && assets::readArchive(contents, archive))
                    for (const assets::PackedFile &packed : archive)
                        found->second.insert(lower(packed.name));
            }
            return found->second;
        }
        // The .txd files of a folder with their textures.
        const std::map<std::string, std::set<std::string>> &texturesIn(const std::string &folder, const fs::path &root)
        {
            const auto [found, made] = s_textures.try_emplace(folder);
            if (!made)
                return found->second;
            for (const fs::path &one : filesIn(root / upper("fpack/" + folder)))
            {
                Bytes contents, txd;
                assets::Archive archive;
                if (extensionOf(utf8(one.filename())) != "fpk" || !load(one, contents) || !assets::readArchive(contents, archive))
                    continue;
                for (const assets::PackedFile &packed : archive)
                    if (extensionOf(packed.name) == "txd" && lower(folderOf(packed.name)) == folder && assets::unpack(packed, txd))
                        for (const assets::Texture &texture : assets::textures(txd))
                            found->second[lower(packed.name)].insert(lower(texture.name));
            }
            return found->second;
        }
        // The textures of a model: "0000_01_ps2.dff" and "0010_ps2.dff" have theirs in "0000_ps2.txd".
        std::string texturesOf(const std::string &model, const std::map<std::string, std::set<std::string>> &all)
        {
            const std::string folder = folderOf(model) + "/", number = leaf(model).substr(0, 4);
            for (const std::string &name : {folder + number + "_ps2.txd", folder + number.substr(0, 2) + "00_ps2.txd"})
                if (all.count(name))
                    return name;
            return std::string();
        }
        // Fills in where a picture goes. models: those that are next to it in the mod; it is for their textures then,
        // as the other costumes of a fighter have textures with the same names. False: there is no such texture.
        bool findTexture(Entry &one, const std::set<std::string> &models, const fs::path &root)
        {
            one.folder = folderOf(one.name);
            one.texture = leaf(one.name).substr(0, leaf(one.name).find_last_of('.'));
            const std::string own = one.folder + ".txd";
            const bool inOwn = texturesIn(folderOf(one.folder), root).count(own) != 0;
            if (inOwn)
                one.folder = folderOf(one.folder);
            const auto &all = texturesIn(one.folder, root);
            const auto has = [&](const std::string &txd) { const auto at = all.find(txd); return at != all.end() && at->second.count(one.texture) != 0; };
            if (inOwn)
            {
                one.txds.insert(own);
                return has(own);
            }
            for (const std::string &model : models)
                if (const std::string txd = texturesOf(model, all); folderOf(model) == one.folder && has(txd))
                    one.txds.insert(txd);
            return std::any_of(all.begin(), all.end(), [&](const auto &txd) { return has(txd.first); });
        }
        bool isFor(const Entry &one, const std::string &name)
        {
            return one.texture.empty() ? one.name == name : extensionOf(name) == "txd" && folderOf(name) == one.folder && (one.txds.empty() || one.txds.count(name));
        }

        bool known(const std::string &name, const fs::path &root)
        {
            return namesIn("fpack/" + folderOf(name), root).count(name) || (isScript(name) && namesIn(kScripts, root).count(name));
        }

        // The entries an archive can have something of, and their stamp (0: none).
        std::vector<Entry> forArchive(const std::string &path, uint64_t &stamp)
        {
            std::vector<Entry> found;
            const std::string folder = folderOf(path).size() > 6 ? folderOf(path).substr(6) : std::string(); // after "fpack/"
            Changes files;
            for (const Entry &one : s_entries)
                if (path == kScripts ? isScript(one.name) : (one.texture.empty() ? folderOf(one.name) : one.folder) == folder)
                {
                    found.push_back(one);
                    files.push_back({one.layer, 0, Change::File, one.name, one.file});
                }
            stamp = found.empty() ? 0 : ps2_game_br4_changes::stampOf(files, s_revision);
            return found;
        }

        // A file of moves: the number of the first, how many there are, where the table of their places is, and
        // the size; then the moves themselves, whose own offsets count from their start. Big end first.
        uint32_t word(const Bytes &data, size_t at)
        {
            return at + 4 > data.size() ? 0 : uint32_t{data[at]} << 24 | uint32_t{data[at + 1]} << 16 | uint32_t{data[at + 2]} << 8 | data[at + 3];
        }
        void setWord(Bytes &data, size_t at, uint32_t value)
        {
            for (int i = 0; i < 4; ++i)
                data[at + static_cast<size_t>(i)] = static_cast<uint8_t>(value >> (24 - 8 * i));
        }
        struct Moves
        {
            uint32_t first = 0, table = 0;
            std::vector<Bytes> parts;           // by number; empty: there is none
            std::vector<uint32_t> places;
        };
        bool readMoves(const Bytes &data, Moves &moves)
        {
            const uint32_t count = word(data, 4);
            moves.first = word(data, 0), moves.table = word(data, 8);
            if (count == 0 || count > 4096 || moves.table < 16 || moves.table > data.size() || (data.size() - moves.table) / 4 < count)
                return false;
            std::set<uint32_t> starts{static_cast<uint32_t>(data.size())};
            for (uint32_t i = 0; i < count; ++i)
            {
                moves.places.push_back(word(data, moves.table + i * 4));
                if (moves.places.back() >= data.size())
                    return false;
                if (moves.places.back())
                    starts.insert(moves.places.back());
            }
            for (const uint32_t place : moves.places)
                moves.parts.push_back(place ? Bytes(data.begin() + place, data.begin() + *starts.upper_bound(place)) : Bytes());
            return true;
        }
        Bytes writeMoves(const Moves &moves, const Bytes &like)
        {
            const size_t count = moves.parts.size();
            Bytes out(like.begin(), like.begin() + 16);
            out.resize((moves.table + count * 4 + 15) & ~size_t{15});
            setWord(out, 4, static_cast<uint32_t>(count));
            std::vector<size_t> order;
            for (size_t i = 0; i < count; ++i)
                if (!moves.parts[i].empty())
                    order.push_back(i);
            std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return moves.places[a] < moves.places[b]; });
            std::map<uint32_t, size_t> done; // two numbers can have one move
            for (const size_t i : order)
            {
                if (const auto [first, made] = done.emplace(moves.places[i], i); !made && moves.parts[first->second] == moves.parts[i])
                {
                    setWord(out, moves.table + i * 4, word(out, moves.table + first->second * 4));
                    continue;
                }
                setWord(out, moves.table + i * 4, static_cast<uint32_t>(out.size()));
                out.insert(out.end(), moves.parts[i].begin(), moves.parts[i].end());
                out.resize((out.size() + 15) & ~size_t{15});
            }
            setWord(out, 12, static_cast<uint32_t>(out.size()));
            return out;
        }
        // But for the zeros that fill up the end.
        bool same(const Bytes &a, const Bytes &b)
        {
            const size_t both = std::min(a.size(), b.size());
            const auto empty = [&](const Bytes &one) { return std::all_of(one.begin() + static_cast<std::ptrdiff_t>(both), one.end(), [](uint8_t byte) { return byte == 0; }); };
            return std::memcmp(a.data(), b.data(), both) == 0 && empty(a) && empty(b);
        }
    }

    bool mergeMoves(Bytes &into, const Bytes &game, const Bytes &changed)
    {
        Moves result, own, theirs;
        if (!readMoves(into, result) || !readMoves(game, own) || !readMoves(changed, theirs) || theirs.first != own.first)
            return false;
        bool any = false;
        for (size_t i = 0; i < theirs.parts.size(); ++i)
        {
            if (theirs.parts[i].empty() || (i < own.parts.size() && same(theirs.parts[i], own.parts[i])))
                continue;
            if (i >= result.parts.size())
                result.parts.resize(i + 1), result.places.resize(i + 1);
            if (result.places[i] == 0)
                result.places[i] = 0xFFFFFFFFu; // a new one goes to the end
            result.parts[i] = theirs.parts[i];
            any = true;
        }
        if (any)
            into = writeMoves(result, into);
        return true;
    }

    namespace
    {
        bool putWith(size_t layer, const std::string &name, const fs::path &file, const std::set<std::string> &models, const fs::path &root)
        {
            std::lock_guard<std::mutex> lock(s_lock);
            std::string wanted = lower(name);
            std::replace(wanted.begin(), wanted.end(), '\\', '/');
            Entry made{layer, wanted, file};
            if (isPicture(file) && isPicture(wanted) ? !findTexture(made, models, root) : !known(wanted, root))
                return false;
            s_entries.erase(std::remove_if(s_entries.begin(), s_entries.end(), [&](const Entry &one) { return one.layer == layer && one.name == wanted; }), s_entries.end());
            // A mod's pictures go into its own .txd files.
            const auto at = std::find_if(s_entries.begin(), s_entries.end(), [&](const Entry &one)
                                         { return one.layer > layer || (one.layer == layer && made.texture.empty() && !one.texture.empty()); });
            s_entries.insert(at, std::move(made));
            ++s_revision;
            return true;
        }
    }

    bool put(size_t layer, const std::string &name, const fs::path &file, const fs::path &root)
    {
        return putWith(layer, name, file, {}, root);
    }

    std::shared_ptr<const Bytes> original(const std::string &name, const fs::path &root)
    {
        const std::string wanted = lower(name);
        std::vector<fs::path> archives = isScript(wanted) ? std::vector<fs::path>{root / upper(kScripts)} : std::vector<fs::path>{};
        for (const fs::path &one : filesIn(root / upper("fpack/" + folderOf(wanted))))
            archives.push_back(one);
        for (const fs::path &one : archives)
        {
            Bytes contents;
            assets::Archive archive;
            if (extensionOf(utf8(one.filename())) != "fpk" || !load(one, contents) || !assets::readArchive(contents, archive))
                continue;
            for (const assets::PackedFile &packed : archive)
                if (Bytes out; lower(packed.name) == wanted && assets::unpack(packed, out))
                    return std::make_shared<const Bytes>(std::move(out));
        }
        return nullptr;
    }

    std::vector<std::string> startingWith(const std::string &start, const fs::path &root)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        std::vector<std::string> found;
        const std::string wanted = lower(start);
        for (const std::string &one : namesIn("fpack/" + folderOf(wanted), root))
            if (one.compare(0, wanted.size(), wanted) == 0)
                found.push_back(one);
        return found;
    }

    int loadFolder(size_t layer, const fs::path &folder, const fs::path &root, const Log &log)
    {
        std::vector<fs::path> files;
        std::error_code ec;
        for (fs::recursive_directory_iterator at(folder, ec), end; !ec && at != end; at.increment(ec))
            if (at->is_regular_file(ec) && extensionOf(utf8(at->path().filename())) != "txt") // notes
                files.push_back(at->path());
        std::sort(files.begin(), files.end());
        const auto nameOf = [&](const fs::path &file) { return utf8(file.lexically_relative(folder).generic_u8string()); };
        std::set<std::string> models;
        for (const fs::path &file : files)
            if (const std::string name = lower(nameOf(file)); extensionOf(name) == "dff")
                models.insert(name);
        int loaded = 0;
        for (const fs::path &file : files)
        {
            const std::string name = nameOf(file);
            if (putWith(layer, name, file, models, root))
                ++loaded;
            else
                log((isPicture(file) ? "the game has no texture " : "the game has no file ") + name);
        }
        return loaded;
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_entries.erase(std::remove_if(s_entries.begin(), s_entries.end(), [&](const Entry &one) { return one.layer == layer; }), s_entries.end());
        ++s_revision;
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_entries.clear();
        s_made.clear();
        s_names.clear();
        s_textures.clear();
        ++s_revision;
    }

    uint64_t stampOf(const std::string &folder)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        uint64_t stamp = 0;
        forArchive("fpack/" + folder + "/", stamp);
        return stamp;
    }

    void updatePlaces(uint8_t *ram, uint32_t ramSize, int stage, const Place &place)
    {
        // The table: its flags, how many there are, and at 8 where they are, 12 bytes each: the name, the place on
        // the disc, and the size in whole sectors (0: the game knows that there is no such file).
        constexpr uint32_t kPlaces = 0x3EFE80;
        const auto fits = [&](uint32_t at, uint32_t bytes) { return at <= ramSize && bytes <= ramSize - at; };
        const auto get = [&](uint32_t at)
        {
            uint32_t value = 0;
            if (fits(at, 4))
                std::memcpy(&value, ram + at, 4);
            return value;
        };
        char folder[24];
        std::snprintf(folder, sizeof folder, "fpack/stg/%03d/", stage);
        const uint32_t count = get(kPlaces) >> 16, table = get(kPlaces + 8) & 0x1FFFFFFFu;
        if (count > 4096 || table == 0 || !fits(table, count * 12))
            return;
        for (uint32_t i = 0; i < count; ++i)
        {
            const uint32_t entry = table + i * 12, at = get(entry) & 0x1FFFFFFFu;
            std::string name;
            for (uint32_t k = at; at && k < ramSize && ram[k] && name.size() < 64; ++k)
                name += static_cast<char>(ram[k]);
            name = lower(name);
            uint32_t now[2] = {get(entry + 4), get(entry + 8)};
            if (now[1] == 0 || (name.rfind("fpack/chr/", 0) != 0 && name.rfind(folder, 0) != 0) || !place(name, now[0], now[1]))
                continue;
            now[1] = (now[1] + 2047) & ~2047u;
            std::memcpy(ram + entry + 4, now, sizeof now);
        }
    }

    std::shared_ptr<const Bytes> file(const std::string &name, const Read &disc, const Log &log)
    {
        const std::string path = lower(name);
        std::vector<Entry> entries;
        uint64_t stamp = 0;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            entries = forArchive(path, stamp);
            if (entries.empty())
                return nullptr;
            if (const auto made = s_made.find(path); made != s_made.end() && made->second.stamp == stamp)
                return made->second.contents;
        }
        Bytes original;
        assets::Archive archive;
        if (path.size() < 5 || path.compare(path.size() - 4, 4, ".fpk") != 0 || !disc(upper(name), original) || !assets::readArchive(original, archive))
            return nullptr;
        bool changed = false;
        uint64_t before = 0, after = 0;
        for (assets::PackedFile &packed : archive)
        {
            before += packed.size;
            Bytes game, result;
            for (const Entry &one : entries)
            {
                if (!isFor(one, lower(packed.name)))
                    continue;
                if (!one.texture.empty())
                {
                    assets::Image image;
                    if (result.empty() && assets::unpack(packed, game))
                        result = game;
                    if (!assets::loadImage(one.file, image))
                        log("could not read the picture " + utf8(one.file));
                    else
                        for (const assets::Texture &texture : assets::textures(result))
                            if (lower(texture.name) == one.texture)
                                assets::writeTexture(result, texture, assets::resized(image, texture.width, texture.height));
                    continue;
                }
                Bytes contents;
                if (!load(one.file, contents))
                    log("could not read " + utf8(one.file));
                else if (extensionOf(one.name) != "mot")
                    result = std::move(contents);
                else if ((game.empty() && !assets::unpack(packed, game)) || !mergeMoves(result = result.empty() ? game : std::move(result), game, contents))
                    log(utf8(one.file) + " is no file of fight moves");
            }
            if (!result.empty() && result != game)
                assets::pack(packed, result), changed = true;
            after += packed.size;
        }
        if (after > before + 256 * 1024)
            log(path + " needs " + std::to_string((after - before) / 1024) + " KB more memory than the game's. If loading never ends, that is too much.");
        const auto contents = changed ? std::make_shared<const Bytes>(assets::writeArchive(archive)) : nullptr;
        std::lock_guard<std::mutex> lock(s_lock);
        s_made[path] = {stamp, contents};
        return contents;
    }

    bool read(const std::string &name, Bytes &out, const Read &disc, const Log &log)
    {
        if (const auto contents = file(name, disc, log))
        {
            out = *contents;
            return true;
        }
        return disc(name, out);
    }
}
