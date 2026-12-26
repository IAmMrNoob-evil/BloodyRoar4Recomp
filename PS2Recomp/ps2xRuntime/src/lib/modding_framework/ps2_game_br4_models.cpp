#include "ps2_game_br4_models.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;

namespace ps2_game_br4_models
{
    namespace
    {
        using namespace ps2_game_br4_changes;

        constexpr size_t kBatch = 42;         // points of a weapon's mesh that fit into the vector unit at once
        constexpr uint32_t kGlow = 40;        // how bright it is without any light, up to 255
        constexpr size_t kMostTriangles = 4000;
        constexpr uint32_t kVersion = 0x1400FFFF;

        struct Point
        {
            std::array<float, 3> place{};
            std::array<float, 2> texture{};
            std::array<int8_t, 3> normal{};
            auto operator<=>(const Point &) const = default;
        };
        using Triangle = std::array<uint32_t, 3>;
        struct Part // all with one material
        {
            std::string material;
            std::vector<Point> points;
            std::vector<Triangle> triangles;
        };
        struct Look
        {
            fs::path picture{};
            uint32_t color = 0xFFFFFFFFu; // 0xAABBGGRR
        };

        bool load(const fs::path &path, Bytes &out)
        {
            std::ifstream in(path, std::ios::binary);
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return !out.empty();
        }

        std::string restOf(std::istringstream &line)
        {
            std::string text;
            std::getline(line, text);
            return trimmed(text);
        }

        std::map<std::string, Look> readLooks(const fs::path &file)
        {
            std::map<std::string, Look> looks;
            std::ifstream in(file);
            std::string text, key, name;
            while (std::getline(in, text))
            {
                std::istringstream line(text);
                if (!(line >> key))
                    continue;
                if (key == "newmtl")
                    looks[name = restOf(line)];
                else if (key == "Kd")
                {
                    float parts[3]{1, 1, 1};
                    line >> parts[0] >> parts[1] >> parts[2];
                    uint32_t color = 0xFF000000u;
                    for (int i = 0; i < 3; ++i) // the file's are linear, like in Blender
                        color |= static_cast<uint32_t>(std::lround(std::pow(std::clamp(parts[i], 0.0f, 1.0f), 1 / 2.2f) * 255)) << (8 * i);
                    looks[name].color = color;
                }
                else if (key == "map_Kd")
                {
                    const std::string path = restOf(line);
                    const fs::path given(std::u8string(path.begin(), path.end())), near = file.parent_path() / given.filename();
                    std::error_code ec;
                    looks[name].picture = fs::exists(near, ec) || given.is_absolute() ? near : file.parent_path() / given;
                }
            }
            return looks;
        }

        // "3/1/2": the numbers of place, texture place and normal; they start at 1, and below 0 counts from the end.
        size_t numbered(const std::string &text, int which, size_t count)
        {
            size_t at = 0;
            for (int i = 0; i < which; ++i)
            {
                at = text.find('/', at);
                if (at == std::string::npos)
                    return SIZE_MAX;
                ++at;
            }
            const long number = std::strtol(text.c_str() + at, nullptr, 10);
            const long place = number > 0 ? number - 1 : number < 0 ? static_cast<long>(count) + number : -1;
            return place >= 0 && static_cast<size_t>(place) < count ? static_cast<size_t>(place) : SIZE_MAX;
        }

        bool readObj(const fs::path &file, std::vector<Part> &parts, std::map<std::string, Look> &looks, std::string &problem)
        {
            std::ifstream in(file);
            if (!in)
                return problem = "there is no such file", false;
            std::vector<std::array<float, 3>> places, normals;
            std::vector<std::array<float, 2>> textures;
            std::vector<std::map<Point, uint32_t>> known;
            std::string text, key;
            size_t part = SIZE_MAX, total = 0;
            const auto use = [&](const std::string &material)
            {
                part = static_cast<size_t>(std::find_if(parts.begin(), parts.end(), [&](const Part &one) { return one.material == material; }) - parts.begin());
                if (part == parts.size())
                    parts.push_back({material, {}, {}}), known.emplace_back();
            };
            while (std::getline(in, text))
            {
                std::istringstream line(text);
                if (!(line >> key))
                    continue;
                if (key == "v" || key == "vn")
                {
                    std::array<float, 3> one{};
                    line >> one[0] >> one[1] >> one[2];
                    (key == "v" ? places : normals).push_back(one);
                }
                else if (key == "vt")
                {
                    std::array<float, 2> one{};
                    line >> one[0] >> one[1];
                    textures.push_back({one[0], 1 - one[1]});
                }
                else if (key == "mtllib")
                {
                    const std::string name = restOf(line);
                    looks.merge(readLooks(file.parent_path() / fs::path(std::u8string(name.begin(), name.end())).filename()));
                }
                else if (key == "usemtl")
                    use(restOf(line));
                else if (key == "f")
                {
                    if (part == SIZE_MAX)
                        use("");
                    std::vector<std::string> corners;
                    for (std::string corner; line >> corner;)
                        corners.push_back(corner);
                    for (size_t i = 2; i < corners.size(); ++i) // a face with more corners is a fan of triangles
                    {
                        const std::string *const used[3] = {&corners[0], &corners[i - 1], &corners[i]};
                        std::array<Point, 3> made;
                        for (int k = 0; k < 3; ++k)
                        {
                            const size_t place = numbered(*used[k], 0, places.size());
                            if (place == SIZE_MAX)
                                return problem = "a face uses a point that is not there", false;
                            made[k].place = places[place];
                            if (const size_t at = numbered(*used[k], 1, textures.size()); at != SIZE_MAX)
                                made[k].texture = textures[at];
                        }
                        std::array<float, 3> a, b;
                        for (size_t k = 0; k < 3; ++k)
                            a[k] = made[1].place[k] - made[0].place[k], b[k] = made[2].place[k] - made[0].place[k];
                        const std::array<float, 3> flat{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
                        if (flat[0] == 0 && flat[1] == 0 && flat[2] == 0)
                            continue;
                        Triangle triangle{};
                        for (size_t k = 0; k < 3; ++k)
                        {
                            const size_t at = numbered(*used[k], 2, normals.size());
                            const std::array<float, 3> normal = at == SIZE_MAX ? flat : normals[at];
                            const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
                            for (size_t n = 0; n < 3 && length > 0; ++n)
                                made[k].normal[n] = static_cast<int8_t>(std::lround(normal[n] / length * 127));
                            const auto [found, isNew] = known[part].try_emplace(made[k], static_cast<uint32_t>(parts[part].points.size()));
                            if (isNew)
                                parts[part].points.push_back(made[k]);
                            triangle[k] = found->second;
                        }
                        parts[part].triangles.push_back(triangle);
                        if (++total > kMostTriangles)
                            return problem = "it has more than " + std::to_string(kMostTriangles) + " triangles, that is too much for the PS2", false;
                    }
                }
            }
            parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Part &one) { return one.triangles.empty(); }), parts.end());
            return !parts.empty() || (problem = "there are no faces in it", false);
        }

        // One long strip that draws all triangles and keeps the side they face.
        std::vector<uint32_t> stripOf(const std::vector<Triangle> &triangles)
        {
            std::map<std::pair<uint32_t, uint32_t>, std::vector<size_t>> edges;
            for (size_t n = 0; n < triangles.size(); ++n)
                for (size_t k = 0; k < 3; ++k)
                    edges[{triangles[n][k], triangles[n][(k + 1) % 3]}].push_back(n);
            std::vector<bool> done(triangles.size());
            std::vector<uint32_t> strip;
            for (size_t n = 0; n < triangles.size(); ++n)
            {
                if (done[n])
                    continue;
                std::vector<uint32_t> best;
                std::set<size_t> used;
                for (size_t k = 0; k < 3; ++k)
                {
                    std::vector<uint32_t> points{triangles[n][k], triangles[n][(k + 1) % 3]};
                    std::set<size_t> taken;
                    for (bool odd = false;; odd = !odd)
                    {
                        const uint32_t a = points[points.size() - 2], b = points.back();
                        const auto edge = odd ? std::pair{b, a} : std::pair{a, b};
                        const auto found = edges.find(edge);
                        size_t next = SIZE_MAX;
                        if (found != edges.end())
                            for (const size_t one : found->second)
                                if (!done[one] && !taken.count(one))
                                {
                                    next = one;
                                    break;
                                }
                        if (next == SIZE_MAX)
                            break;
                        taken.insert(next);
                        for (const uint32_t point : triangles[next])
                            if (point != a && point != b)
                                points.push_back(point);
                    }
                    if (points.size() > best.size())
                        best = points, used = taken;
                }
                for (const size_t one : used)
                    done[one] = true;
                done[n] = true;
                if (!strip.empty())
                {
                    strip.push_back(strip.back()), strip.push_back(best[0]);
                    if (strip.size() % 2)
                        strip.push_back(best[0]);
                }
                strip.insert(strip.end(), best.begin(), best.end());
            }
            return strip;
        }

        // ---- the file ----

        template <class Value>
        void add(Bytes &to, const Value &value)
        {
            const auto *const from = reinterpret_cast<const uint8_t *>(&value);
            to.insert(to.end(), from, from + sizeof value);
        }
        template <class Value>
        Bytes all(std::initializer_list<Value> values)
        {
            Bytes made;
            for (const Value &one : values)
                add(made, one);
            return made;
        }
        Bytes words(std::initializer_list<uint32_t> values) { return all<uint32_t>(values); }
        Bytes operator+(Bytes a, const Bytes &b)
        {
            a.insert(a.end(), b.begin(), b.end());
            return a;
        }
        Bytes chunk(uint32_t kind, const Bytes &body)
        {
            return words({kind, static_cast<uint32_t>(body.size()), kVersion}) + body;
        }
        Bytes text(const std::string &value)
        {
            Bytes made(value.begin(), value.end());
            made.resize((made.size() + 4) & ~size_t{3});
            return chunk(2, made);
        }
        constexpr uint32_t kStruct = 1, kExtension = 3, kTexture = 6, kMaterial = 7, kMaterials = 8, kFrames = 0xE, kGeometry = 0xF, kClump = 0x10,
                           kAtomic = 0x14, kGeometries = 0x1A, kWay = 0x1F, kMipmap = 0x110, kSkin = 0x116, kSkeleton = 0x11E, kNotes = 0x11F, kMeshes = 0x50E, kNative = 0x510;

        // A command that puts count values of a size into the vector unit.
        void unpack(Bytes &to, uint32_t code, uint32_t address, const Bytes &values, uint32_t count)
        {
            to = std::move(to) + words({0, 0x05000000, 0x01000105, code << 24 | count << 16 | address}) + values;
            to.resize((to.size() + 15) & ~size_t{15});
        }

        // Like the game's weapons: the points as lists of commands for the graphics chip, with the weights (all on the one bone) behind them.
        Bytes nativeMesh(const std::vector<Point> &points)
        {
            struct Batch
            {
                size_t start, count;
                Bytes body;
            };
            std::vector<Batch> batches;
            for (size_t start = 0;; start += kBatch - 2)
            {
                const size_t count = std::min(points.size() - start, kBatch);
                const bool last = start + kBatch >= points.size();
                Bytes places, textures, normals, colors;
                for (size_t i = start; i < start + count; ++i)
                    add(places, points[i].place), add(textures, points[i].texture), add(normals, points[i].normal),
                        add(colors, 0xFF000000u | kGlow * 0x010101u);
                const auto number = static_cast<uint32_t>(count);
                Bytes body;
                unpack(body, 0x68, 0x8000, places, number);
                unpack(body, 0x64, 0x8001, textures, number);
                unpack(body, 0x6E, 0xC002, colors, number);
                unpack(body, 0x6A, 0x8003, normals, number);
                const uint32_t end = last ? 0x11000000 : 0;
                batches.push_back({start, count, std::move(body) + words({0x04000000u | number, batches.empty() ? 0x15000000u : 0x17000000u, end, end})});
                if (last)
                    break;
            }
            size_t weights = 0;
            for (const Batch &one : batches)
                weights += 48 + one.body.size();
            weights /= 16;
            Bytes made;
            for (const Batch &one : batches)
            {
                const auto count = static_cast<uint32_t>(one.count);
                made = std::move(made) + words({0x30000000u | count, static_cast<uint32_t>(weights + one.start), 0x01000105, 0x6C000000u | count << 16 | 0x8004}) +
                       words({0x10000000, 0, 0, 0}) +
                       words({(&one == &batches.back() ? 0x60000000u : 0x10000000u) | static_cast<uint32_t>(one.body.size() / 16), 0, 0, 0}) + one.body;
            }
            for (size_t i = 0; i < points.size(); ++i)
                made = std::move(made) + words({0x3F800004, 0, 0, 0}); // all of it, on bone 0
            return made;
        }

        Bytes modelFile(const std::vector<Part> &parts, const std::vector<std::string> &names, int bone)
        {
            const Bytes unmoved = all<float>({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
            const auto number = static_cast<uint32_t>(bone);
            // The game only counts bones that have their number in a note like this.
            std::string title("Softimage User Data", 20), value = "BONETAG=" + std::string(bone < 10 ? "0" : "") + std::to_string(bone);
            value += '\0';
            const Bytes tag = words({1, 20}) + Bytes(title.begin(), title.end()) + words({3, 1, static_cast<uint32_t>(value.size())}) + Bytes(value.begin(), value.end());
            const Bytes frames = chunk(kStruct, words({3}) + unmoved + words({0xFFFFFFFF, 3}) + unmoved + words({0, 3}) + unmoved + words({1, 3})) +
                                 chunk(kExtension, {}) +
                                 chunk(kExtension, chunk(kSkeleton, words({0x100, 0xFFFFFFFF, 1, 0x1000, 36, number, 0, 3}))) +
                                 chunk(kExtension, chunk(kSkeleton, words({0x100, number, 0})) + chunk(kNotes, tag));

            Bytes materials = words({static_cast<uint32_t>(parts.size())}), table, native = words({4});
            for (size_t i = 0; i < parts.size(); ++i)
                add(materials, 0xFFFFFFFFu);
            materials = chunk(kStruct, materials);
            uint32_t points = 0, triangles = 0, longest = 0;
            std::array<float, 3> low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
            for (size_t i = 0; i < parts.size(); ++i)
            {
                materials = std::move(materials) +
                            chunk(kMaterial, chunk(kStruct, words({0, 0xFFFFFFFF, 0x12345687, 1}) + all<float>({1, 0, 1})) +
                                                 chunk(kTexture, chunk(kStruct, words({0x00011102})) + text(names[i]) + chunk(2, words({0})) +
                                                                     chunk(kExtension, chunk(kMipmap, words({0x0FE8})))) +
                                                 chunk(kExtension, {}));
                std::vector<Point> drawn;
                for (const uint32_t point : stripOf(parts[i].triangles))
                    drawn.push_back(parts[i].points[point]);
                const auto length = static_cast<uint32_t>(drawn.size());
                table = std::move(table) + words({length, static_cast<uint32_t>(i)});
                Bytes mesh = nativeMesh(drawn);
                mesh.resize(mesh.size() + 15);
                native = std::move(native) + words({static_cast<uint32_t>(mesh.size()), 0}) + mesh;
                points += static_cast<uint32_t>(parts[i].points.size()), triangles += static_cast<uint32_t>(parts[i].triangles.size()), longest += length;
                for (const Point &one : parts[i].points)
                    for (size_t k = 0; k < 3; ++k)
                        low[k] = std::min(low[k], one.place[k]), high[k] = std::max(high[k], one.place[k]);
            }
            std::array<float, 4> ball{(low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2, 0};
            for (size_t k = 0; k < 3; ++k)
                ball[3] += (high[k] - low[k]) * (high[k] - low[k]) / 4;
            ball[3] = std::sqrt(ball[3]);

            Bytes shape = words({0x0101003D, triangles, points, 1});
            add(shape, ball);
            shape = std::move(shape) + words({0, 0});
            Bytes skin = words({4, 0x00010101}); // one bone, one used, one for each point; then which one
            skin.push_back(0);
            skin = std::move(skin) + all<float>({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}) + words({points, 0, 0, 0, 0, 0, 0});
            const Bytes geometry = chunk(kGeometry, chunk(kStruct, shape) + chunk(kMaterials, materials) +
                                                        chunk(kExtension, chunk(kMeshes, words({1, static_cast<uint32_t>(parts.size()), longest}) + table) +
                                                                              chunk(kNative, chunk(kStruct, native)) + chunk(kSkin, chunk(kStruct, skin))));
            const Bytes atomic = chunk(kAtomic, chunk(kStruct, words({0, 0, 5, 0})) + chunk(kExtension, chunk(kWay, words({0x131, 0x00011002}))));
            return chunk(kClump, chunk(kStruct, words({1, 0, 0})) + chunk(kFrames, frames) + chunk(kGeometries, chunk(kStruct, words({1})) + geometry) + atomic +
                                     chunk(kExtension, {}));
        }
    }

    bool make(const fs::path &file, int bone, const std::string &tag, const Read &disc, Model &model, std::string &problem)
    {
        model = {};
        const std::string kind = extensionOf(lower(utf8(file.filename())));
        if (kind == "dff")
        {
            if (!load(file, model.shape))
                return problem = "there is no such file", false;
            fs::path textures = file;
            load(textures.replace_extension(".txd"), model.textures);
            return true;
        }
        if (kind != "obj")
            return problem = "it has to be an .obj (or a .dff of the game's)", false;

        std::vector<Part> parts;
        std::map<std::string, Look> looks;
        if (!readObj(file, parts, looks, problem))
            return false;

        // The textures are made like ones of Nagi's, which are there in these sizes.
        struct Pattern
        {
            int size;
            const char *name;
        };
        constexpr Pattern kPatterns[] = {{32, "pantsu"}, {64, "te"}, {128, "ashi"}};
        Bytes archiveFile, like;
        assets::Archive archive;
        if (disc("FPACK/CHR/NAG/0000.FPK", archiveFile) && assets::readArchive(archiveFile, archive))
            for (const assets::PackedFile &one : archive)
                if (lower(one.name) == "chr/nag/0000_ps2.txd")
                    assets::unpack(one, like);
        model.textures = assets::emptyTextures(like);
        std::vector<std::string> names;
        for (const Part &part : parts)
        {
            Look look;
            if (const auto found = looks.find(part.material); found != looks.end())
                look = found->second;
            if (look.picture.empty())
                for (const char *const ending : {".png", ".tga", ".bmp", ".jpg"})
                {
                    fs::path near = file;
                    std::error_code ec;
                    if (parts.size() == 1 && look.picture.empty() && fs::exists(near.replace_extension(ending), ec))
                        look.picture = near;
                }
            assets::Image image;
            if (!look.picture.empty() && !assets::loadImage(look.picture, image))
                return problem = "could not read the picture " + utf8(look.picture.filename()), false;
            if (image.width == 0)
                image = {32, 32, std::vector<uint32_t>(32 * 32, look.color)};
            const int longest = std::max(image.width, image.height);
            const Pattern &pattern = kPatterns[longest <= 32 ? 0 : longest <= 64 ? 1 : 2];
            names.push_back(tag + "_" + std::to_string(names.size()));
            if (!assets::addTexture(model.textures, like, pattern.name, names.back(), assets::resized(image, pattern.size, pattern.size)))
                return problem = "could not make its texture", false;
            model.triangles += static_cast<int>(part.triangles.size());
        }
        model.shape = modelFile(parts, names, bone);
        return true;
    }
}
