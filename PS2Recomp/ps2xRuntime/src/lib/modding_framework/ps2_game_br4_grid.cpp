#include "ps2_game_br4_grid.h"
#include "ps2_game_br4_costumes.h"
#include "ps2_game_br4_script.h"

#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <mutex>

namespace menus = ps2_game_br4_menus;

namespace ps2_game_br4_grid
{
    namespace
    {
        using namespace ps2_game_br4_script;

        // The game's portraits, by its own numbers.
        struct Fighter
        {
            int id;
            const char *name;
            uint32_t u, v;       // of the portrait in picture 8
            uint32_t lockShared; // the shared value that is 0 while the fighter is a secret (0: never is)
        };
        constexpr std::array<Fighter, 18> kFighters{{
            {PS2X_FIGHTER_NAGI, "NAGI", 0, 0, 0},
            {PS2X_FIGHTER_YUGO, "YUGO", 56, 0, 0},
            {PS2X_FIGHTER_BAKURYU, "BAKURYU", 112, 0, 0},
            {PS2X_FIGHTER_GADO, "GADO", 168, 0, 0},
            {PS2X_FIGHTER_SHENLONG, "SHENLONG", 336, 76, 0},
            {PS2X_FIGHTER_STUN, "STUN", 280, 0, 0},
            {PS2X_FIGHTER_URIKO, "URIKO", 336, 0, 0},
            {PS2X_FIGHTER_ALICE, "ALICE", 392, 0, 0},
            {PS2X_FIGHTER_XION, "XION", 448, 0, 0},
            {PS2X_FIGHTER_RYOHO_MANA, "RYOHO&MANA", 0, 76, 0},
            {PS2X_FIGHTER_BUSUZIMA, "BUSUZIMA", 56, 76, 0},
            {PS2X_FIGHTER_LONG, "LONG", 112, 76, 21},
            {PS2X_FIGHTER_SHINA, "SHINA", 168, 76, 22},
            {PS2X_FIGHTER_RYOHO_DRAGON, "RYOHO&DRAGON", 224, 0, 20},
            {PS2X_FIGHTER_URANUS, "URANUS", 224, 76, 23},
            {PS2X_FIGHTER_KOHRYU, "KOHRYU", 280, 76, 24},
            {PS2X_FIGHTER_JENNY, "JENNY", 392, 76, 0},
            {PS2X_FIGHTER_REIJI, "REIJI", 448, 76, 0},
        }};
        constexpr int kSlots = static_cast<int>(kFighters.size());
        int costumesOf(int slot) { return ps2_game_br4_costumes::count(kFighters[slot].id); }
        constexpr uint32_t kSecretU = 56, kSecretV = 152; // the "?" portrait
        constexpr int kWidth = 56, kHeight = 76, kColumns = 9;
        constexpr int kCentreX = 316, kTop = 250, kRoomX = 620, kRoomY = 2 * kHeight;
        constexpr uint32_t kPlain = 0xFFFFFFFFu;

        // Where the script (g_select) gets an instruction of ours, and what must be there.
        enum Role : uint8_t
        {
            kMade,   // the portraits and the locks are done; a "wait"
            kFrame,  // the call the grid spends its time in, waiting for the screen to end
            kPlace,  // looks up the place and the costumes of the portrait under a cursor
            kLeft,
            kRight,
            kUp,
            kDown,
            kLoop,   // start of a cursor's loop, once a frame
            kAccept, // a choice that the game would take
            kRandom, // start: a fighter was picked at random
            kLabel,  // the picture that names the costume
            kLoaded, // the screen's pictures have their numbers
            kRuleLeft, // a side's costume: not the one the other side has; every frame
            kRuleRight,
            kPanel,  // gives a player's side the fighter's big picture and name; every frame
            kRoles
        };
        struct Hook
        {
            uint32_t offset, bytes, expected;
        };
        constexpr uint32_t kScriptSize = 47776;
        constexpr std::array<Hook, kRoles> kHooks{{
            {0x2CE4, 4, op(0x01, 0x00, 1)},
            {0x2610, 8, kCall},
            {0x5144, 16, op(0x22, 0x01)},
            {0x4BC0, 12, op(0x23, 0x02)},
            {0x4C34, 12, op(0x23, 0x01)},
            {0x4CA8, 12, op(0x23, 0x00)},
            {0x4D00, 12, op(0x23, 0x00)},
            {0x4AC0, 8, kCall},
            {0x4D78, 4, op(0x01, 0x04, 4)},
            {0x7484, 16, op(0x22, 0x01)},
            {0x5078, 16, op(0x22, 0x01)},
            {0x2074, 4, op(0x03, 0x04, 0, 0x13)},
            {0x4F60, 8, op(0x1D, 0x12, 3)},
            {0x4FEC, 8, op(0x1D, 0x12, 3)},
            {0x34C4, 16, op(0x22, 0x02)},
        }};
        constexpr uint32_t kAfterMove = 0x4E8C; // puts the cursor where it belongs now
        constexpr uint32_t kRefuse = 0x4DD4;    // the "no" sound, then the same
        constexpr uint32_t kRemember = 0x5ADC;  // what the game does after each lookup
        constexpr uint32_t kPickAgain = 0x7374;

        enum OurOp : uint8_t
        {
            kHook = kGridOps, // role in the third byte
            kKeepNew,         // keeps the element just created
            kKeepLabel,       // the same, for the costume's name
            kKeepName,        // and for the name of a portrait
            kGoOn             // the elements are there now: role
        };
        constexpr uint32_t kStubs = 0x000EF800u; // 0x40 bytes per role
        constexpr uint32_t kFrameLoop = kStubs + kRoles * 0x40u;
        constexpr uint32_t kNames = kFrameLoop + 0x40u, kNameRoom = 0x20u; // of the costumes, then of the portraits, for each player
        static_assert(kNames + 4 * kNameRoom <= menus::kArenaEnd);

        // Variables: of a cursor's screen, then of the grid's (its portraits follow kFirst).
        constexpr uint32_t kSlot = 0x00, kCostume = 0x01, kCostumes = 0x05, kX = 0x12, kY = 0x13, kFirst = 0x20;
        constexpr uint32_t kNew = 0x10;
        constexpr uint32_t kBar = 0x22, kType = 0x23; // the bar at the big picture, and "type-1P" on it
        constexpr uint32_t kFace = 0x21, kLogo = 0x22;  // the big picture and the name, on a side's own screen
        constexpr uint32_t kElementSize = 0x1B8u, kElementFlags = 0x04u, kElementV = 0x48u, kElementText = 0xD0u;
        constexpr uint32_t kPlayerRegister = 6u * 4u, kSideRegister = 2u * 4u;
        constexpr uint32_t kGridPicture = 8; // the number of the game's picture with all portraits
        constexpr size_t kNameLength = 14; // what fits on the bar
        constexpr size_t kLongestName = 20, kLargeName = 12; // letters under the big picture, and in the large font
        constexpr int kSideX[2] = {128, 512}, kNameY = 212;
        constexpr uint32_t kGold = 0xFF50C8FFu;
        constexpr int kAway = -2000; // the game does not draw what is that far left

        struct CellLayer
        {
            size_t layer;
            int item;
            bool hasFighter = false, hasColor = false;
            int slot = -1, costume = -1;
            uint32_t color = kPlain;
            std::array<int, 4> pictures{}; // by ps2_game_br4_pictures::Kind
            std::string name;
            std::vector<int> costumes;
            int health = 0, beast = 0;
        };
        // One side's big picture and name.
        struct Panel
        {
            int fighter = 0;    // the one the game shows there
            int32_t label = -1; // the element for a name in text
        };
        struct Cursor
        {
            int item = 0, slot = -1, costume = 0, player = 0;
            int before = -1; // the costume to go back to when leaving a portrait that has its own
            uint32_t revision = 0;
            uint64_t frame = 0; // when its loop last ran
            int32_t label = -1; // the element with the name of an added costume
        };
        struct Screen
        {
            uint32_t base = 0;
            uint32_t context = 0;          // the grid's UI context
            uint32_t revision = 0;
            bool made = false, full = false;
            bool touched = false;          // not as the game made it any more
            std::vector<int32_t> pool;     // elements of added portraits
            std::array<bool, kSlots> secret{};
            std::map<uint32_t, Cursor> cursors; // by their UI context
            std::map<uint32_t, Panel> panels;   // too
        };

        std::recursive_mutex s_lock;
        std::vector<CellLayer> s_cells;               // by layer
        std::map<size_t, std::map<int, bool>> s_open; // layer, slot
        std::map<size_t, int> s_columns;
        Screen s_screen;
        int s_choosing = -1;
        int s_chosen[2]{}; // the portrait each side took last; the game itself only remembers the fighter
        struct Pick
        {
            int item, fighter, costume;
        };
        std::vector<Pick> s_picks[2]; // what each side took since the grid opened: several for a team
        uint32_t s_revision = 1;
        uint64_t s_frame = 1;

        uint32_t revision() { return s_revision + menus::revision(); }

        int slotOf(int fighter)
        {
            for (int i = 0; i < kSlots; ++i)
                if (kFighters[i].id == fighter)
                    return i;
            return -1;
        }

        bool secret(int slot)
        {
            bool closed = s_screen.secret[slot];
            for (const auto &[layer, slots] : s_open)
                if (const auto found = slots.find(slot); found != slots.end())
                    closed = !found->second;
            return closed;
        }

        CellLayer &cellLayer(size_t layer, int item)
        {
            for (CellLayer &cell : s_cells)
                if (cell.layer == layer && cell.item == item)
                    return cell;
            const auto at = std::find_if(s_cells.begin(), s_cells.end(), [&](const CellLayer &cell) { return cell.layer > layer; });
            CellLayer made{};
            made.layer = layer;
            made.item = item;
            return *s_cells.insert(at, made);
        }

        // The portraits in rows in the room the game has for them: at its own size as long as they fit in two.
        void arrange(Grid &grid, int columns)
        {
            const int count = static_cast<int>(grid.cells.size());
            if (!count)
                return;
            const auto rowsFor = [&](int perRow) { return (count + perRow - 1) / perRow; };
            double scale = 1.0;
            const auto fit = [&](int rows)
            { return std::min({1.0, static_cast<double>(kRoomY) / (rows * kHeight), static_cast<double>(kRoomX) / (columns * kWidth)}); };
            if (columns > 0)
                scale = fit(rowsFor(columns));
            else
                for (int rows = 2; rows <= 8; ++rows)
                {
                    columns = std::max(kColumns, rowsFor(rows));
                    scale = fit(rowsFor(columns));
                    if (scale * rows * kHeight >= kRoomY - 1) // the width is no problem
                        break;
                }
            grid.percent = static_cast<int>(scale * 100.0);
            scale = grid.percent / 100.0;
            for (int i = 0; i < count; ++i)
            {
                const int row = i / columns, inRow = std::min(columns, count - row * columns);
                grid.cells[i].x = static_cast<int>(std::lround(kCentreX + (i % columns - (inRow - 1) / 2.0) * kWidth * scale));
                grid.cells[i].y = static_cast<int>(std::lround(kTop + (row + 0.5) * kHeight * scale));
            }
        }

        bool active(const Grid &grid) { return grid.changed || s_screen.touched || ps2_game_br4_costumes::any(); }

        int32_t variable(const Memory &memory, uint32_t number)
        {
            return static_cast<int32_t>(memory.get(memory.get(memory.get(kCurrentContext)) + number * 4));
        }
        void setVariable(const Memory &memory, uint32_t number, int32_t value)
        {
            memory.put(memory.get(memory.get(kCurrentContext)) + number * 4, static_cast<uint32_t>(value));
        }

        // Puts a cursor on a portrait: its fighter (a button keeps the one before) and costume.
        void enter(const Memory &memory, Cursor &cursor, const Grid &grid, const Cell &cell)
        {
            int slot = cell.slot;
            if (slot < 0)
            {
                slot = variable(memory, kSlot);
                if (slot < 0 || slot >= kSlots || secret(slot)) // the game takes no choice on a secret one
                    for (const Cell &other : grid.cells)
                        if (other.slot >= 0 && !secret(other.slot))
                        {
                            slot = other.slot;
                            break;
                        }
            }
            setVariable(memory, kSlot, slot);
            if (cursor.before >= 0)
                setVariable(memory, kCostume, cursor.before);
            cursor.before = cell.costume >= 0 ? variable(memory, kCostume) : -1;
            if (cell.costume >= 0)
                setVariable(memory, kCostume, std::min(cell.costume, costumesOf(slot) - 1));
            cursor.item = cell.item;
            cursor.slot = slot;
        }

        // The portrait a cursor is on. The game itself changes only the fighter's number (at the start, and for a
        // random one), so with another number it is that fighter's own portrait, or else the first one there is.
        const Cell *under(const Memory &memory, Cursor &cursor, const Grid &grid)
        {
            const int slot = variable(memory, kSlot);
            for (const Cell &cell : grid.cells)
                if (cell.item == cursor.item && cursor.slot == slot && (cell.slot == slot || cell.slot < 0))
                    return &cell;
            if (!cursor.item) // the screen opens: back to where the player was, in the costume of then
                for (const Cell &cell : grid.cells)
                    if (cell.item == s_chosen[cursor.player] && cell.slot == slot)
                    {
                        const int32_t costume = variable(memory, kCostume);
                        enter(memory, cursor, grid, cell);
                        setVariable(memory, kCostume, costume);
                        if (cell.costume >= 0)
                            cursor.before = 0;
                        return &cell;
                    }
            const Cell *found = nullptr;
            for (const Cell &cell : grid.cells)
                if (cell.slot == slot && (!found || cell.item == slot + 1))
                    found = &cell;
            for (const Cell &cell : grid.cells)
                if (cell.slot >= 0 && !secret(cell.slot) && !found)
                    found = &cell;
            if (!found && !grid.cells.empty())
                found = &grid.cells.front();
            if (found)
                enter(memory, cursor, grid, *found);
            return found;
        }

        // Whether triangle comes to a costume on a portrait: its own ones, or else those that are no other portrait's.
        bool allowed(const Grid &grid, const Cell &cell, int number)
        {
            const int costume = ps2_game_br4_costumes::find(kFighters[cell.slot].id, number);
            if (!cell.costumes.empty())
                return std::find(cell.costumes.begin(), cell.costumes.end(), costume) != cell.costumes.end();
            return std::none_of(grid.cells.begin(), grid.cells.end(), [&](const Cell &other)
                                { return std::find(other.costumes.begin(), other.costumes.end(), costume) != other.costumes.end(); });
        }

        // The costume a cursor gets for the one it is at: the first from there on that is allowed and that the other
        // side does not have, or else one that it has too.
        int costumeFor(const Grid &grid, const Cell &cell, const Cursor &cursor, int number)
        {
            if (std::none_of(grid.cells.begin(), grid.cells.end(), [&](const Cell &one) { return one.slot == cell.slot && !one.costumes.empty(); }))
                return number; // no mod has any: only the game's rule
            const int count = costumesOf(cell.slot);
            int same = -1;
            for (int i = 0; i < count; ++i)
            {
                const int next = (number + i) % count;
                if (!allowed(grid, cell, next))
                    continue;
                const bool taken = std::any_of(s_screen.cursors.begin(), s_screen.cursors.end(), [&](const auto &entry)
                                               { return entry.second.player != cursor.player && entry.second.slot == cell.slot && entry.second.item &&
                                                        entry.second.costume == next; });
                if (!taken)
                    return next;
                if (same < 0)
                    same = next;
            }
            return same < 0 ? number : same;
        }

        // The next portrait in a direction: round within a row, and up or down to the nearest of the next row.
        const Cell *next(const Grid &grid, const Cell &from, Role direction)
        {
            const Cell *best = nullptr, *first = nullptr, *last = nullptr;
            for (const Cell &cell : grid.cells)
            {
                if (cell.y == from.y)
                {
                    if (!first)
                        first = &cell;
                    last = &cell;
                    if (direction == kLeft && cell.x < from.x)
                        best = &cell;
                    if (direction == kRight && cell.x > from.x && !best)
                        best = &cell;
                }
                else if ((direction == kUp && cell.y < from.y) || (direction == kDown && cell.y > from.y))
                {
                    const int rows = best ? std::abs(cell.y - from.y) - std::abs(best->y - from.y) : -1;
                    if (rows < 0 || (rows == 0 && std::abs(cell.x - from.x) < std::abs(best->x - from.x)))
                        best = &cell;
                }
            }
            if (!best && direction == kLeft)
                best = last;
            if (!best && direction == kRight)
                best = first;
            return best;
        }

        uint32_t ourOp(OurOp what, Role role) { return op(kOurs, what, role); }
        uint32_t stub(Role role) { return kStubs + role * 0x40u; }

        size_t added(const Grid &grid)
        {
            return static_cast<size_t>(std::count_if(grid.cells.begin(), grid.cells.end(), [](const Cell &cell) { return cell.item > kSlots; }));
        }

        // Every portrait in its place.
        void layout(const Memory &memory, Code &code, const Grid &grid)
        {
            // The game's first portrait is the parent of the others: their places count from it.
            int parentX = kAway, parentY = kTop;
            for (const Cell &cell : grid.cells)
                if (cell.item == 1)
                    parentX = cell.x, parentY = cell.y;
            const auto put = [&](uint32_t element, bool parent, int x, int y)
            { code({kPosition, element, static_cast<uint32_t>(parent ? x : x - parentX), static_cast<uint32_t>(parent ? y : y - parentY)}); };
            const bool scaled = grid.percent != 100 || s_screen.touched;
            std::array<bool, kSlots> shown{};
            size_t used = 0;
            for (const Cell &cell : grid.cells)
            {
                uint32_t element = var(kFirst + static_cast<uint32_t>(cell.item - 1));
                if (cell.item > kSlots)
                {
                    if (used >= s_screen.pool.size())
                        continue; // no room was left for it
                    element = static_cast<uint32_t>(s_screen.pool[used++]);
                    code({kParent, element, var(kFirst)});
                }
                else
                    shown[cell.item - 1] = true;
                put(element, cell.item == 1, cell.x, cell.y);
                const bool hidden = cell.slot < 0 || secret(cell.slot);
                const int own = cell.slot >= 0 && hidden ? 0 : ps2_game_br4_pictures::number(cell.small);
                code({kUse, element, own ? static_cast<uint32_t>(own) : kGridPicture});
                if (own)
                    code({kPicture, element, 0, 0, kWidth, kHeight});
                else
                    code({kPicture, element, hidden ? kSecretU : kFighters[cell.slot].u, hidden ? kSecretV : kFighters[cell.slot].v, kWidth, kHeight});
                code({kColor, element, cell.color});
                if (scaled)
                    code({kScale, element, static_cast<uint32_t>(grid.percent), static_cast<uint32_t>(grid.percent), 1});
            }
            for (int i = 0; i < kSlots; ++i)
                if (!shown[i])
                    put(var(kFirst + static_cast<uint32_t>(i)), i == 0, kAway, kTop);
            for (; used < s_screen.pool.size(); ++used)
                put(static_cast<uint32_t>(s_screen.pool[used]), false, kAway, kTop);
            for (int i = 0; i < kSlots; ++i)
                if (kFighters[i].lockShared)
                    code({kSetShared, kFighters[i].lockShared, secret(i) ? 0u : 1u});
            s_screen.touched = true;
            s_screen.revision = revision();
            (void)memory;
        }

        // What a side shows in place of the game's for its fighter: numbers of pictures (0: the game's).
        struct Look
        {
            int big = 0, logo = 0;
            std::string name;
        };
        Look look(const Grid &grid, int player, int fighter)
        {
            const Cursor *cursor = nullptr; // the player's last one
            for (const auto &[context, one] : s_screen.cursors)
                if (one.player == player && one.slot >= 0 && kFighters[one.slot].id == fighter && (!cursor || one.frame > cursor->frame))
                    cursor = &one;
            Look out;
            if (!cursor)
                return out;
            int big = 0;
            bool started = false; // whether the costume is still the one the portrait starts with
            for (const Cell &cell : grid.cells)
                if (cell.item == cursor->item)
                {
                    big = cell.big;
                    started = cell.costume < 0 || cell.costume == cursor->costume;
                    out.logo = ps2_game_br4_pictures::number(cell.logo);
                    out.name = cell.name.substr(0, kLongestName);
                }
            const int worn = ps2_game_br4_costumes::portrait(fighter, cursor->costume);
            out.big = ps2_game_br4_pictures::number(worn && (!big || !started) ? worn : big);
            return out;
        }

        // Whether the element with a name is still the one made here: the game makes a side's screen anew.
        bool stillThere(const Memory &memory, uint32_t context, int32_t label, uint32_t text)
        {
            const uint32_t element = memory.get(context + 8) + static_cast<uint32_t>(label) * kElementSize;
            return label >= 0 && static_cast<uint32_t>(label) < memory.get(context + 12) && (memory.get(element + kElementFlags) & 2u) &&
                   memory.get(element + kElementText) == text;
        }
    }

    std::vector<std::string> names()
    {
        std::vector<std::string> out;
        for (const Fighter &fighter : kFighters)
            out.emplace_back(fighter.name);
        return out;
    }

    Grid grid()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Grid out;
        for (const menus::Shown &shown : menus::shown(PS2X_MENU_FIGHTERS))
        {
            Cell cell{shown.item, shown.own, -1, kPlain, 0, 0};
            out.changed = out.changed || shown.own != static_cast<int>(out.cells.size());
            for (const CellLayer &layer : s_cells)
                if (layer.item == cell.item)
                {
                    out.changed = true;
                    if (layer.hasFighter)
                        cell.slot = layer.slot, cell.costume = layer.costume;
                    if (layer.hasColor)
                        cell.color = layer.color;
                    using ps2_game_br4_pictures::Kind;
                    for (const auto &[kind, own] : {std::pair{Kind::Small, &cell.small}, {Kind::Big, &cell.big}, {Kind::Name, &cell.logo}, {Kind::Bar, &cell.bar}})
                        if (const int picture = layer.pictures[static_cast<size_t>(kind)])
                            *own = picture;
                    if (!layer.name.empty())
                        cell.name = layer.name;
                    cell.costumes.insert(cell.costumes.end(), layer.costumes.begin(), layer.costumes.end());
                    if (layer.health)
                        cell.health = layer.health;
                    if (layer.beast)
                        cell.beast = layer.beast;
                }
            // Only the fighter's own count, as a mod may have changed the fighter; it starts in the first.
            cell.costumes.erase(std::remove_if(cell.costumes.begin(), cell.costumes.end(), [&](int costume)
                                               {
                                                   const int number = ps2_game_br4_costumes::numberOf(costume);
                                                   return cell.slot < 0 || number < 0 || ps2_game_br4_costumes::find(kFighters[cell.slot].id, number) != costume;
                                               }),
                                cell.costumes.end());
            if (!cell.costumes.empty() && cell.costume < 0)
                cell.costume = ps2_game_br4_costumes::numberOf(cell.costumes.front());
            out.cells.push_back(cell);
        }
        const int columns = s_columns.empty() ? 0 : s_columns.rbegin()->second;
        out.changed = out.changed || out.cells.size() != kFighters.size() || columns || !s_open.empty();
        arrange(out, columns);
        return out;
    }

    std::vector<int> pictures()
    {
        const Grid now = grid();
        std::vector<int> out;
        for (const auto which : {&Cell::small, &Cell::big, &Cell::logo})
            for (const Cell &cell : now.cells)
                if (cell.*which)
                    out.push_back(cell.*which);
        for (const int picture : ps2_game_br4_costumes::portraits())
            out.push_back(picture);
        return out;
    }

    bool setFighter(size_t layer, int item, int fighter, int costume)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const int slot = slotOf(fighter);
        if (!menus::exists(PS2X_MENU_FIGHTERS, item) || (fighter != 0 && slot < 0))
            return false;
        CellLayer &cell = cellLayer(layer, item);
        cell.hasFighter = fighter != 0;
        cell.slot = slot;
        cell.costume = std::min(costume, costumesOf(std::max(slot, 0)) - 1);
        ++s_revision;
        return true;
    }

    bool setColor(size_t layer, int item, uint32_t color)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!menus::exists(PS2X_MENU_FIGHTERS, item))
            return false;
        CellLayer &cell = cellLayer(layer, item);
        cell.hasColor = true;
        cell.color = color;
        ++s_revision;
        return true;
    }

    bool setPicture(size_t layer, int item, ps2_game_br4_pictures::Kind kind, const std::filesystem::path &file)
    {
        const int picture = file.empty() ? 0 : ps2_game_br4_pictures::add(layer, kind, file);
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!menus::exists(PS2X_MENU_FIGHTERS, item) || (!picture && !file.empty()))
            return false;
        cellLayer(layer, item).pictures[static_cast<size_t>(kind)] = picture;
        ++s_revision;
        return true;
    }

    bool setName(size_t layer, int item, const std::string &name)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!menus::exists(PS2X_MENU_FIGHTERS, item))
            return false;
        cellLayer(layer, item).name = name;
        ++s_revision;
        return true;
    }

    bool addCostume(size_t layer, int item, int costume)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!menus::exists(PS2X_MENU_FIGHTERS, item) || ps2_game_br4_costumes::numberOf(costume) < 0)
            return false;
        std::vector<int> &costumes = cellLayer(layer, item).costumes;
        if (std::find(costumes.begin(), costumes.end(), costume) == costumes.end())
            costumes.push_back(costume);
        ++s_revision;
        return true;
    }

    bool setHealth(size_t layer, int item, int health, int beast)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!menus::exists(PS2X_MENU_FIGHTERS, item) || health < 0 || beast < 0)
            return false;
        CellLayer &cell = cellLayer(layer, item);
        cell.health = health, cell.beast = beast;
        ++s_revision;
        return true;
    }

    Cell chosen(int side, int fighter, int costume)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Grid now = grid();
        for (const bool exact : {true, false}) // the costume can be another in the end
            for (auto pick = s_picks[side & 1].rbegin(); pick != s_picks[side & 1].rend(); ++pick)
                if (pick->fighter == fighter && (pick->costume == costume || !exact))
                    for (const Cell &cell : now.cells)
                        if (cell.item == pick->item && cell.slot == slotOf(fighter))
                            return cell;
        return {};
    }

    std::vector<int> costumesIn(int item)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Grid now = grid();
        std::vector<int> out;
        for (const Cell &cell : now.cells)
            if (cell.item == item && cell.slot >= 0)
                for (int number = 0; number < costumesOf(cell.slot); ++number)
                    if (allowed(now, cell, number))
                        out.push_back(number);
        return out;
    }

    bool fighterIn(int item, int &fighter, int &costume)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        for (const Cell &cell : grid().cells)
            if (cell.item == item && cell.slot >= 0)
            {
                fighter = kFighters[cell.slot].id;
                costume = std::max(cell.costume, 0);
                if (!cell.costumes.empty() && std::find(cell.costumes.begin(), cell.costumes.end(), ps2_game_br4_costumes::find(fighter, costume)) == cell.costumes.end())
                    costume = std::max(ps2_game_br4_costumes::numberOf(cell.costumes.front()), 0);
                return true;
            }
        return false;
    }

    bool choose(int side, int item, int &fighter, int &costume)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (item == 0)
            s_picks[side & 1].clear();
        if (!fighterIn(item, fighter, costume))
            return false;
        s_picks[side & 1] = {{item, fighter, costume}};
        return true;
    }

    std::vector<Cell> allChosen()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Grid now = grid();
        std::vector<Cell> out;
        for (const Cell &cell : now.cells)
            if (std::any_of(std::begin(s_picks), std::end(s_picks), [&](const std::vector<Pick> &picks)
                            { return std::any_of(picks.begin(), picks.end(), [&](const Pick &pick) { return pick.item == cell.item; }); }))
                out.push_back(cell);
        return out;
    }

    bool unlock(size_t layer, int fighter, int state)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const int slot = slotOf(fighter);
        if (slot < 0 || !kFighters[slot].lockShared)
            return false;
        if (state < 0)
        {
            s_open[layer].erase(slot);
            if (s_open[layer].empty())
                s_open.erase(layer);
        }
        else
            s_open[layer][slot] = state != 0;
        ++s_revision;
        return true;
    }

    bool setColumns(size_t layer, int columns)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (columns < 0 || columns > 40)
            return false;
        if (columns)
            s_columns[layer] = columns;
        else
            s_columns.erase(layer);
        ++s_revision;
        return true;
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_cells.erase(std::remove_if(s_cells.begin(), s_cells.end(), [&](const CellLayer &cell) { return cell.layer == layer; }), s_cells.end());
        s_open.erase(layer);
        s_columns.erase(layer);
        ++s_revision;
    }

    void reset()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_cells.clear();
        s_open.clear();
        s_columns.clear();
        s_screen = {};
        s_choosing = -1;
        s_chosen[0] = s_chosen[1] = 0;
        s_picks[0].clear(), s_picks[1].clear();
        ++s_revision;
    }

    int cursor(int player, int *fighter, int *costume)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (player < 0)
            player = s_choosing;
        for (const auto &[context, cursor] : s_screen.cursors)
            if (cursor.player == player && cursor.item && cursor.slot >= 0 && cursor.frame + 3 >= s_frame)
            {
                if (fighter)
                    *fighter = kFighters[cursor.slot].id;
                if (costume)
                    *costume = cursor.costume;
                return cursor.item;
            }
        return 0;
    }

    void newFrame()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        ++s_frame;
    }

    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, uint32_t size)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        base &= 0x1FFFFFFFu;
        if (size != kScriptSize || !memory.fits(base, size) || ramSize < menus::kArenaEnd)
            return false;
        for (const Hook &hook : kHooks)
            if (memory.get(base + hook.offset) != hook.expected)
                return false;
        for (int i = 0; i < kRoles; ++i)
        {
            // What the game's own instruction does, then on after it.
            const Hook &hook = kHooks[i];
            Code code;
            for (uint32_t at = 0; at < hook.bytes; at += 4)
                code({memory.get(base + hook.offset + at)});
            code({kJump, hook.offset + hook.bytes});
            std::memcpy(ram + stub(static_cast<Role>(i)), code.words.data(), code.words.size() * 4);
            if (i != kFrame)
                memory.put(base + hook.offset, ourOp(kHook, static_cast<Role>(i)));
        }
        // The same wait for the end of the screen as the game's, with a look at the mods' changes every frame.
        const uint32_t loop = kFrameLoop + 12 - base;
        const uint32_t wait[] = {kSetShared, 1, 1, op(0x01, 0x00, 1), ourOp(kHook, kFrame), op(0x1D, 0x12, 3), 1,
                                 op(0x22, 0x01), loop, var(kNew), 1, kReturn};
        std::memcpy(ram + kFrameLoop, wait, sizeof wait);
        memory.put(base + kHooks[kFrame].offset + 4, kFrameLoop - base);
        s_screen = {};
        s_screen.base = base;
        ps2_game_br4_costumes::choosing(ram, ramSize);
        std::cerr << "[menus] character grid ready for mods" << std::endl;
        return true;
    }

    bool isOurs(const uint8_t *ram, uint32_t ramSize, uint32_t pc)
    {
        pc &= 0x1FFFFFFFu;
        return pc + 4 <= ramSize && ram[pc] == kOurs && ram[pc + 1] >= kGridOps && ram[pc + 1] < kFightOps;
    }

    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc, uint32_t thread, const menus::Invoke &invoke)
    {
        std::unique_lock<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        const uint32_t word = memory.get(pc);
        const OurOp what = static_cast<OurOp>((word >> 8) & 0xFF);
        const Role role = static_cast<Role>((word >> 16) & 0xFF);
        Screen &screen = s_screen;
        const uint32_t context = memory.get(kCurrentContext);

        if (what == kKeepNew)
        {
            const int32_t element = variable(memory, kNew);
            if (element >= 0)
                screen.pool.push_back(element);
            else if (!screen.full)
            {
                screen.full = true;
                std::cerr << "[menus] the character grid has no room for more portraits" << std::endl;
            }
            return pc + 4;
        }
        if (what == kKeepLabel)
        {
            screen.cursors[context].label = variable(memory, kNew);
            return pc + 4;
        }
        if (what == kKeepName)
        {
            screen.panels[context].label = variable(memory, kNew);
            return pc + 4;
        }
        if (role >= kRoles || !screen.base)
            return 0;

        const Grid now = grid();
        Code code;
        const auto leave = [&]() -> uint32_t // the code made, which goes on by itself
        {
            const uint32_t at = emit(memory, code);
            return at ? at : stub(role);
        };
        const auto finish = [&](uint32_t to) -> uint32_t
        {
            code({kJump, to});
            return leave();
        };

        if (role == kLoaded)
        {
            const std::vector<uint32_t> loading = ps2_game_br4_pictures::loading();
            if (loading.empty())
                return stub(role);
            ps2_game_br4_pictures::freeNumbers(ram, ramSize);
            code.words = loading;
            return finish(stub(role) - screen.base);
        }
        if (role == kPanel)
        {
            const int player = memory.get(thread + kSideRegister) == 1 ? 1 : 0;
            const uint32_t text = kNames + static_cast<uint32_t>(2 + player) * kNameRoom;
            Panel &panel = screen.panels[context];
            if (what == kHook)
            {
                panel.fighter = variable(memory, kNew);
                if (!stillThere(memory, context, panel.label, text - screen.base))
                    panel.label = -1;
            }
            const Look own = look(now, player, panel.fighter);
            const bool written = !own.logo && !own.name.empty();
            if (!own.big && !own.logo && !written && panel.label < 0)
                return stub(role);
            if (written && panel.label < 0 && what == kHook)
            {
                code({kSetVar, 0xFFFFFFFFu, var(kNew), kNewElement, 0, 1, 0, 80, ourOp(kKeepName, role), ourOp(kGoOn, role)});
                return leave();
            }
            // The game's own first, then what is different.
            code({kSetVar, static_cast<uint32_t>(panel.fighter), var(kNew), kCall, stub(role) - screen.base});
            if (own.big) // to the right on the left side, which the game does not do with all fighters
                code({kUse, var(kFace), static_cast<uint32_t>(own.big), kMirror, var(kFace), player ? 0u : 1u});
            if (own.logo)
                code({kUse, var(kLogo), static_cast<uint32_t>(own.logo), kPicture, var(kLogo), 0, 0, 256, 64});
            if (panel.label >= 0)
            {
                const uint32_t label = static_cast<uint32_t>(panel.label);
                if (written)
                {
                    const bool large = own.name.size() <= kLargeName;
                    const int width = static_cast<int>(own.name.size()) * (large ? 16 : 10);
                    memory.text(text, own.name, kNameRoom);
                    code({kUse, var(kLogo), 0xFFFFFFFFu, kFont, label, large ? 0u : 2u, kColor, label, kGold, kTextShadow, label, 1});
                    code({kSetText, label, text - screen.base, kPosition, label, static_cast<uint32_t>(kSideX[player] - width / 2),
                          static_cast<uint32_t>(kNameY - 8), kVisible, label});
                }
                else
                    code({kHidden, label});
            }
            code({kReturn});
            return leave();
        }

        if (role == kMade || role == kFrame)
        {
            const uint32_t after = role == kMade ? stub(kMade) - screen.base : kFrameLoop + 20 - screen.base;
            if (what == kHook && role == kMade)
            {
                screen.pool.clear();
                screen.cursors.clear();
                s_picks[0].clear(), s_picks[1].clear();
                screen.full = screen.touched = false;
                screen.made = true;
                screen.context = context;
                for (int i = 0; i < kSlots; ++i)
                {
                    float v = 0;
                    const uint32_t bits = memory.get(memory.get(context + 8) + static_cast<uint32_t>(variable(memory, kFirst + i)) * kElementSize + kElementV);
                    std::memcpy(&v, &bits, sizeof v);
                    screen.secret[i] = kFighters[i].lockShared && v > kSecretV - 1.0f;
                }
            }
            if (!active(now) || (role == kFrame && what == kHook && screen.revision == revision()))
                return role == kMade ? stub(kMade) : pc + 4;
            const size_t needed = added(now);
            if (what == kHook && !screen.full && needed > screen.pool.size())
            {
                for (size_t i = screen.pool.size(); i < needed; ++i)
                    code({kSetVar, 0xFFFFFFFFu, var(kNew), kNewElement, 0, 8, 0, 90, ourOp(kKeepNew, role)});
                code({ourOp(kGoOn, role)});
                return leave();
            }
            layout(memory, code, now);
            return finish(after);
        }

        Cursor &cursor = screen.cursors[context];
        cursor.player = static_cast<int>(memory.get(thread + kPlayerRegister)) == 1 ? 1 : 0;

        if (role == kRuleLeft || role == kRuleRight)
        {
            if (what == kHook) // the game's rule first
            {
                code({kCall, stub(role) - screen.base, ourOp(kGoOn, role)});
                return leave();
            }
            const int number = variable(memory, kCostume);
            const Cell *const cell = under(memory, cursor, now);
            const int right = cell && cell->slot >= 0 ? costumeFor(now, *cell, cursor, number) : number;
            cursor.costume = right;
            if (right != number)
                code({kSetVar, static_cast<uint32_t>(right), var(kCostume), kSetShared, role == kRuleLeft ? 14u : 15u, static_cast<uint32_t>(right)});
            code({kReturn});
            return leave();
        }
        if (role == kLabel)
        {
            const int slot = variable(memory, kSlot);
            const std::string name = slot >= 0 && slot < kSlots ? ps2_game_br4_costumes::name(kFighters[slot].id, variable(memory, kCostume)) : std::string();
            if (name.empty() && cursor.label < 0)
                return stub(role);
            if (name.empty())
            {
                code({kHidden, static_cast<uint32_t>(cursor.label)});
                return finish(stub(role) - screen.base);
            }
            if (cursor.label < 0 && what == kGoOn) // no room for one more element
                return stub(role);
            if (cursor.label < 0)
            {
                code({kSetVar, 0xFFFFFFFFu, var(kNew), kNewElement, 0, 1, 0, 80, ourOp(kKeepLabel, role), ourOp(kGoOn, role)});
                return leave();
            }
            const uint32_t label = static_cast<uint32_t>(cursor.label), text = kNames + static_cast<uint32_t>(cursor.player) * kNameRoom;
            memory.text(text, name, kNameLength + 1);
            code({kPicture, var(kBar), 0, 0, 144, 16, kPicture, var(kType), 0, 0, 0, 0});
            code({kFont, label, 2, kColor, label, 0xFFE0E0E0u, kTextShadow, label, 1, kSetText, label, text - screen.base});
            code({kParent, label, var(kBar), kPosition, label, 14, 1, kVisible, label, kReturn});
            return leave();
        }

        if (role == kRandom)
        {
            const int slot = variable(memory, kSlot);
            bool here = false, any = false;
            for (const Cell &cell : now.cells)
                if (cell.slot >= 0 && !secret(cell.slot))
                    any = true, here = here || cell.slot == slot;
            return finish(active(now) && any && !here ? kPickAgain : stub(role) - screen.base);
        }

        const Cell *const cell = under(memory, cursor, now);
        if (role == kLoop)
        {
            cursor.costume = variable(memory, kCostume);
            cursor.frame = s_frame;
            if (cell && active(now) && cursor.revision != revision())
            {
                code({kCall, kHooks[kPlace].offset, kMoveTo, var(kFirst), var(kX), var(kY), 3});
                cursor.revision = revision();
                return finish(stub(role) - screen.base);
            }
            return stub(role);
        }
        if (role == kAccept)
        {
            if (!cell)
                return stub(role);
            const bool button = cell->slot < 0;
            const int item = cell->item;
            s_choosing = cursor.player;
            lock.unlock(); // the mod may change the grid
            const int answer = menus::choose(PS2X_MENU_FIGHTERS, item, invoke);
            lock.lock();
            s_choosing = -1;
            if (answer == PS2X_MENU_DEFAULT && !button)
            {
                s_chosen[cursor.player] = item;
                s_picks[cursor.player].push_back({item, kFighters[cursor.slot].id, variable(memory, kCostume)});
            }
            if (answer == PS2X_MENU_DEFAULT)
                return button ? finish(kRefuse) : stub(role);
            code({kSound, 1, 0x3F, 0});
            return finish(kAfterMove);
        }
        if (!active(now) || !cell)
            return stub(role);
        if (role == kPlace)
        {
            code({kSetVar, static_cast<uint32_t>(cell->x), var(kX), kSetVar, static_cast<uint32_t>(cell->y), var(kY)});
            code({kSetVar, static_cast<uint32_t>(costumesOf(cursor.slot)), var(kCostumes)});
            code({kScale, var(kFirst), static_cast<uint32_t>(now.percent), static_cast<uint32_t>(now.percent), 1});
            code({kCall, kRemember, kReturn});
            return leave();
        }
        if (const Cell *const to = next(now, *cell, role))
            enter(memory, cursor, now, *to);
        code({kSound, 0, 0x3F, 0});
        return finish(kAfterMove);
    }
}
