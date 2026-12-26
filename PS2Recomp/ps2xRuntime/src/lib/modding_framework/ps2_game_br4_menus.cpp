#include "ps2_game_br4_menus.h"
#include "ps2_game_br4_grid.h"
#include "ps2_game_br4_script.h"
#include "ps2_game_br4_stages.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <map>
#include <mutex>
#include <set>

namespace ps2_game_br4_menus
{
    namespace
    {
        using namespace ps2_game_br4_script;

        enum Role : uint8_t
        {
            kCreate,  // the rows were just created
            kShow,    // end of the code that shows the menu (a "return")
            kHide,    // end of the code that hides it (a "return")
            kUp,      // cursor up: "take 1 from the cursor", a sound, then a jump to the drawing
            kDown,
            kConfirm, // cross was pressed (0: the game does nothing then)
            kDraw,    // start of the code that colours the rows
            kTick,    // once a frame while the menu is open, right after a "wait"
            kGlint,   // moves the light along the chosen item's line
            kClose,   // start of the code that folds the menu up
            kStartAt, // reads where the item chosen in the menu before was, to unfold from there
            kStartAtToo, // the same when it opens at once, coming back from a screen further on
            kHelpFor, // sets the help text for the cursor, where the drawing does not
            kRoles
        };
        enum Layout : uint8_t
        {
            kTwoColumns, // the main menu
            kHexList,    // a column of hexagons with a line and a label each, as in the options
            kPanel       // rows of text, mostly in a box, as in the pause menu
        };

        // Numbers like 0x21 are script variables holding an element (0: none).
        struct GameItem
        {
            const char *label;
            uint32_t text; // script offset of the label
            uint8_t var, hex, glow, line;
            std::vector<uint8_t> extras;  // more texts in the row: its value
            std::vector<uint32_t> help;   // the help texts shown for it
            std::vector<uint32_t> values; // "LABEL <VALUE>" texts the game switches between
        };
        struct Variant
        {
            int menu;
            int script;
            Layout layout;
            uint32_t offsets[kRoles];
            uint8_t sizes[kRoles]; // of the instruction there
            uint32_t setup;        // "call" of the code that makes the panel (0: it has room enough)
            uint32_t resume;       // pause: what RESUME does
            uint32_t back;         // drawing after a key, then on with the loop
            uint32_t shared;       // the shared value with the help text's number (0: no help)
            int window;            // that help text's place in kHelpWindows
            uint8_t last;          // variable with the last item's number, where that depends on the mode
            uint8_t container, glint, box;
            uint32_t chosen, idle; // label colours
            uint8_t pictures[3];   // hexagon, glow, line
            int from[2];           // where that item is without mods: the menu's own place follows from it
            uint8_t title;
            int titleY, boxY, boxW, boxH, first, lines;
            int width;             // letters up to the value: labels end there
            int highest, lowest;
            std::vector<GameItem> items;
        };
        struct Script
        {
            uint32_t size;
            uint64_t hash;
            const char *name;
        };
        // "If the number is not 1 go on", "show text", ...
        struct HelpWindow
        {
            int script;
            uint32_t at;
            uint8_t element, number; // variables
            uint32_t back;           // where to go on after the text (0: return)
        };

#include "ps2_game_br4_menu_table.inc"

        const std::vector<Variant> &table() { return kVariants; }

        // The session (0x3FEED0): flags, of which 1 leaves the main menu's choice to the script (CAREER and
        // OPTIONS set it) while without it the game starts the chosen mode by itself; and its phase.
        constexpr uint32_t kSession = 0x003FEED0u, kScriptChooses = 1u, kPhase = 0xCu;
        constexpr uint32_t kPads = 0x003EE140u, kPadSize = 0x4Cu, kPressed = 0x10u, kStartOrCross = 0x840u;
        constexpr uint32_t kAllPads = 4u; // the place of the one that merges them all
        constexpr uint32_t kCross = 0x40u, kTriangle = 0x10u;
        constexpr uint32_t kChosenSound = 7u, kBackSound = 5u;
        enum OurOp : uint8_t
        {
            kHook,     // variant and role in the last two bytes
            kKeepNew,  // variant, part; then the row's place in the pool: keeps the element just created
            kGoOn,     // variant and role: the elements are there now, make the rest
            kHelpHook  // help window: a text is about to be chosen by its number
        };

        constexpr uint32_t kCursor = 0x00, kLastValue = 0x03, kNew = 0x10, kScratch = 0x12;

        constexpr uint32_t kElementSize = 0x1B8u, kElementColor = 0x138u;
        constexpr uint32_t kGreyed = 0xFF808080u;
        constexpr int kAddedCursor = 0x40; // cursor values of added items; the game's own count from 0
        constexpr size_t kMaxItems = 64;   // per menu, the game's included
        constexpr int kFirstSubmenu = 100;
        constexpr uint32_t kOurHelp = 0x4000u; // help numbers of ours; the game's are below 0x200

        // In the arena, after the ring for made code. ps2_game_br4_grid has 0xEF800-0xEFFFF.
        constexpr uint32_t kStubs = 0x000EB000u;     // 0x40 bytes per variant and role
        constexpr uint32_t kSetup = 0x000EF000u;
        constexpr uint32_t kHelpStubs = 0x000EF100u; // 0x40 bytes per help window
        constexpr uint32_t kTexts = 0x000F0000u;     // 0x80 bytes per item changed: label, help
        constexpr uint32_t kMaxTexts = (kArenaEnd - kTexts) / 0x80u;
        constexpr uint32_t kHelpAt = 0x20u;
        constexpr size_t kMaxLabel = 0x1F, kMaxHelp = 0x5F;

        struct TextLayer
        {
            size_t layer;
            bool hasLabel, hasHelp;
            std::string label, help;
        };
        struct SelectLayer
        {
            size_t layer;
            ps2x_menu_fn fn;
            void *user;
            int submenu; // opened instead of calling fn (0: none)
        };
        struct Item
        {
            bool game = false;
            bool back = false; // a submenu's BACK
            size_t owner = 0;
            bool dropped = false; // its mod was stopped
            std::string label, help;
            std::vector<TextLayer> texts;
            std::vector<size_t> hiddenBy;
            std::vector<std::pair<size_t, int>> before;
            std::vector<SelectLayer> selects;
            uint32_t helpChanges = 0;
        };
        struct Menu
        {
            std::string name, title; // of a submenu
            std::vector<Item> items; // an item's number is its place + 1
        };

        // One open (or prepared) menu.
        struct Live
        {
            uint32_t base = 0;
            uint32_t context = 0; // its UI context
            uint32_t revision = 0;
            bool full = false;
            bool touched = false;     // not as the game made it any more
            uint32_t sound = 0;       // play this at the next frame
            uint64_t lastFrame = 0;   // when its loop last ran
            uint64_t lastStop = 0;    // when a mod last stopped the start of a mode
            uint32_t first[kRoles]{}; // the instruction words our own replaced
            std::vector<std::array<int32_t, 4>> pool; // the elements of added rows; any added item can use any of them
            struct Page
            {
                int menu;
                uint32_t cursor; // where it was in the menu before
            };
            std::vector<Page> pages; // the submenus open, the last one showing
            std::set<int> hidden;    // the game's rows we hid
            std::map<uint8_t, int> places;             // where the game put elements whose place we change
            std::map<uint32_t, std::string> originals; // of texts changed in the script itself
            std::array<uint32_t, 2> title{};           // the title's text and flags as the game set them
        };

        std::recursive_mutex s_lock;
        std::map<int, Menu> s_menus;
        std::map<size_t, Live> s_live; // by variant
        std::map<std::pair<int, int>, uint32_t> s_texts; // place of each menu's item in kTexts
        uint32_t s_revision = 1;
        uint64_t s_frame = 1;

        // The menus whose rows are not in the table: character select's portraits and the stages.
        bool isPictures(int menu) { return menu == PS2X_MENU_FIGHTERS || menu == PS2X_MENU_STAGES; }

        std::vector<Item> *itemsOf(int menu)
        {
            auto found = s_menus.find(menu);
            if (found == s_menus.end())
            {
                Menu made;
                for (const Variant &variant : table())
                    if (variant.menu == menu)
                        for (const GameItem &own : variant.items)
                            if (std::none_of(made.items.begin(), made.items.end(), [&](const Item &i) { return i.label == own.label; }))
                            {
                                Item item;
                                item.game = true;
                                item.label = own.label;
                                made.items.push_back(std::move(item));
                            }
                if (isPictures(menu))
                    for (const std::string &name : menu == PS2X_MENU_FIGHTERS ? ps2_game_br4_grid::names() : ps2_game_br4_stages::names())
                    {
                        Item item;
                        item.game = true;
                        item.label = name;
                        made.items.push_back(std::move(item));
                    }
                if (made.items.empty())
                    return nullptr;
                found = s_menus.emplace(menu, std::move(made)).first;
            }
            return &found->second.items;
        }

        Item *itemAt(int menu, int number)
        {
            auto *items = itemsOf(menu);
            if (!items || number < 1 || static_cast<size_t>(number) > items->size() || (*items)[number - 1].dropped)
                return nullptr;
            return &(*items)[number - 1];
        }

        std::string clean(const char *text, size_t most)
        {
            std::string out;
            for (; text && *text && out.size() < most; ++text)
                out.push_back(*text >= 0x20 && *text < 0x7F ? *text : ' ');
            return out.empty() ? std::string(" ") : out;
        }

        std::string labelOf(const Item &item)
        {
            std::string label = item.label;
            for (const auto &text : item.texts)
                if (text.hasLabel)
                    label = text.label;
            return label;
        }

        // nullopt-like: false when the item has the game's own help.
        bool helpOf(const Item &item, std::string &help)
        {
            bool found = !item.game;
            help = item.game ? std::string() : item.help;
            for (const auto &text : item.texts)
                if (text.hasHelp)
                {
                    help = text.help;
                    found = true;
                }
            return found;
        }

        // A row: the item's slot (place in its menu) and, for the game's own, its number in the variant;
        // for an added one, its place in the pool.
        struct Row
        {
            int slot;
            int own; // -1: added
            int pool = -1;
            int cursor() const { return own >= 0 ? own : kAddedCursor + slot; }
        };

        // The rows a menu shows, top to bottom. variant: the kind of screen it is on (null for a submenu).
        std::vector<Row> rowsOf(int menu, const Variant *variant, int last = -1)
        {
            const auto &items = *itemsOf(menu);
            std::vector<Row> rows;
            if (variant)
                for (size_t own = 0; own < variant->items.size() && (last < 0 || own <= static_cast<size_t>(last)); ++own)
                    for (size_t slot = 0; slot < items.size(); ++slot)
                        if (items[slot].game && items[slot].label == variant->items[own].label)
                            rows.push_back({static_cast<int>(slot), static_cast<int>(own)});
            if (isPictures(menu))
                for (size_t slot = 0; slot < items.size() && items[slot].game; ++slot)
                    rows.push_back({static_cast<int>(slot), static_cast<int>(slot)});
            const size_t games = rows.size();
            for (const bool back : {false, true})
                for (size_t slot = 0; slot < items.size(); ++slot)
                    if (!items[slot].game && !items[slot].dropped && items[slot].back == back)
                        rows.push_back({static_cast<int>(slot), -1});
            if (menu == PS2X_MENU_STAGES) // RANDOM stays the last one
                std::rotate(rows.begin() + static_cast<std::ptrdiff_t>(games) - 1, rows.begin() + static_cast<std::ptrdiff_t>(games), rows.end());
            for (size_t slot = 0; slot < items.size(); ++slot)
            {
                if (items[slot].before.empty())
                    continue;
                const auto at = std::find_if(rows.begin(), rows.end(), [&](const Row &r) { return r.slot == static_cast<int>(slot); });
                if (at == rows.end())
                    continue;
                const int target = items[slot].before.back().second - 1;
                const Row row = *at;
                const auto to = std::find_if(rows.begin(), rows.end(), [&](const Row &r) { return r.slot == target; });
                if (target >= 0 && (to == rows.end() || target == row.slot))
                    continue; // this kind of fight has no such item: stay
                rows.erase(at);
                rows.insert(target < 0 ? rows.end()
                                       : std::find_if(rows.begin(), rows.end(), [&](const Row &r) { return r.slot == target; }),
                            row);
            }
            rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const Row &r) { return !items[r.slot].hiddenBy.empty(); }),
                       rows.end());
            int pool = 0;
            for (Row &row : rows)
                if (row.own < 0)
                    row.pool = pool++;
            return rows;
        }

        // The room for an item's texts (slot -1: a submenu's title); the last one is shared if there are too many.
        uint32_t textNumber(int menu, int slot)
        {
            const auto next = std::min<uint32_t>(static_cast<uint32_t>(s_texts.size()), kMaxTexts - 1);
            return s_texts.emplace(std::pair{menu, slot}, next).first->second;
        }
        uint32_t textAt(int menu, int slot) { return kTexts + textNumber(menu, slot) * 0x80u; }

        uint32_t helpNumber(int menu, int slot)
        {
            // Changes with the text, since some help lines only follow the number.
            return kOurHelp + textNumber(menu, slot) * 2 + ((*itemsOf(menu))[slot].helpChanges & 1);
        }

        uint32_t ourOp(OurOp what, size_t variant, uint8_t last)
        {
            return op(kOurs, what, static_cast<uint8_t>(variant), last);
        }

        uint32_t stub(size_t variant, Role role)
        {
            return kStubs + static_cast<uint32_t>((variant * kRoles + role) * 0x40u);
        }

        // Presses as the game's scripts see them this frame.
        bool pressed(const Memory &memory, uint32_t button)
        {
            return memory.get(kPads + kAllPads * kPadSize + kPressed) & button;
        }
        void swallow(const Memory &memory, uint32_t button)
        {
            for (const uint32_t pad : {0u, 1u, kAllPads})
            {
                const uint32_t at = kPads + pad * kPadSize + kPressed;
                memory.put(at, memory.get(at) & ~button);
            }
        }

        class Maker
        {
        public:
            Maker(const Memory &memory, size_t index, Live &live)
                : m_memory(memory), m_index(index), m_variant(table()[index]), m_live(live),
                  m_context(live.context), m_vars(memory.get(m_context)),
                  m_menu(live.pages.empty() ? m_variant.menu : live.pages.back().menu), m_items(*itemsOf(m_menu))
            {
                m_last = m_variant.last ? static_cast<int>(value(m_variant.last)) : -1;
                m_rows = rowsOf(m_menu, live.pages.empty() ? &m_variant : nullptr, m_last);
                if (live.full) // rows there are no elements for
                    m_rows.erase(std::remove_if(m_rows.begin(), m_rows.end(), [&](const Row &r) { return r.pool >= static_cast<int>(live.pool.size()); }),
                                 m_rows.end());
            }

            int menu() const { return m_menu; }
            const std::vector<Row> &rows() const { return m_rows; }
            uint32_t cursor() const { return value(kCursor); }
            void setCursor(uint32_t to) const { setValue(kCursor, to); }

            int current() const
            {
                const int now = static_cast<int>(cursor());
                for (size_t i = 0; i < m_rows.size(); ++i)
                    if (m_rows[i].cursor() == now)
                        return static_cast<int>(i);
                return -1;
            }

            void move(int step) const
            {
                if (m_rows.empty())
                    return;
                const int count = static_cast<int>(m_rows.size());
                int now = current();
                if (now < 0)
                    now = step > 0 ? count - 1 : 1;
                for (int tries = 0; tries < count; ++tries)
                {
                    now = (now + step + count) % count;
                    if (!greyed(m_rows[now]))
                        break;
                }
                setCursor(static_cast<uint32_t>(m_rows[now].cursor()));
            }

            // Code for elements that are still missing; false if there is nothing to create.
            bool create(Code &code) const
            {
                size_t needed = 0;
                for (const Row &row : m_rows)
                    needed += row.own < 0;
                if (m_live.full || needed <= m_live.pool.size())
                    return false;
                for (size_t i = m_live.pool.size(); i < needed; ++i)
                    for (int part = 0; part < parts(); ++part)
                    {
                        code({kSetVar, 0xFFFFFFFFu, var(kNew)});
                        if (panel())
                            code({kNewElement, 0, 1, 0, 0});
                        else if (part == kLabel)
                            code({kNewElement, 0, 1, 0, 98});
                        else
                            code({kNewElement, 0, m_variant.pictures[part - 1], 0, part == kLine ? 98u : 97u});
                        code({ourOp(kKeepNew, m_index, static_cast<uint8_t>(part)), static_cast<uint32_t>(i)});
                    }
                return true;
            }

            // Every row in its place, with its text. creating: the game has made its rows but not the title yet.
            void layout(Code &code, bool creating)
            {
                m_live.revision = s_revision;
                if (!m_live.touched && !changed())
                    return; // exactly the game's own
                m_live.touched = true;
                rememberPlaces();
                const int count = static_cast<int>(m_variant.items.size());
                for (int own = 0; own < count && (m_last < 0 || own <= m_last); ++own)
                {
                    const bool here = std::any_of(m_rows.begin(), m_rows.end(), [&](const Row &r) { return r.own == own; });
                    const GameItem &item = m_variant.items[own];
                    if (!here)
                    {
                        for (const uint8_t e : {item.var, item.hex, item.glow, item.line})
                            if (e)
                                code({kHidden, var(e)});
                        for (const uint8_t e : item.extras)
                            code({kHidden, var(e)});
                        m_live.hidden.insert(own);
                    }
                    else if (m_live.hidden.erase(own))
                    {
                        for (const uint8_t e : {item.var, item.hex, item.line}) // the glow is the highlight's
                            if (e)
                                code({kVisible, var(e)});
                        for (const uint8_t e : item.extras)
                            code({kVisible, var(e)});
                    }
                }
                size_t used = 0;
                for (const Row &row : m_rows)
                {
                    used += row.own < 0;
                    text(row);
                }
                for (size_t i = used; i < m_live.pool.size(); ++i)
                    for (int part = 0; part < parts(); ++part)
                        code({kHidden, static_cast<uint32_t>(m_live.pool[i][part])});
                switch (m_variant.layout)
                {
                case kTwoColumns:
                    layoutTwoColumns(code);
                    break;
                case kHexList:
                    layoutHexList(code);
                    break;
                default:
                    layoutPanel(code, creating);
                }
            }

            void hide(Code &code) const
            {
                for (const auto &elements : m_live.pool)
                    for (int part = 0; part < parts(); ++part)
                        code({kHidden, static_cast<uint32_t>(elements[part])});
            }

            // The menu folds up: the added hexagons go together with the game's.
            void close(Code &code) const
            {
                hide(code);
                for (const auto &elements : m_live.pool)
                    if (!panel())
                        code({kMoveTo, static_cast<uint32_t>(elements[kHex]), 0, 0, 9});
            }

            // The added rows' colours; the game's own code does its own rows, unless this returns true.
            bool draw(Code &code)
            {
                if (current() < 0 && !m_rows.empty())
                    setCursor(static_cast<uint32_t>(m_rows.front().cursor()));
                const int now = current();
                for (size_t i = 0; i < m_rows.size(); ++i)
                {
                    const Row &row = m_rows[i];
                    if (row.own >= 0 || element(row, kLabel) == kNone)
                        continue;
                    const bool chosen = static_cast<int>(i) == now;
                    if (!panel())
                    {
                        code({kPicture, element(row, kHex), chosen ? 0u : 96u, 0, 96, 80});
                        code({kColor, element(row, kHex), chosen ? 0xFFFFFFFFu : 0x80FFFFFFu});
                        code({chosen ? kVisible : kHidden, element(row, kGlow)});
                        code({kPicture, element(row, kLine), 192, chosen ? 16u : 0u, 64, 16});
                    }
                    code({kColor, element(row, kLabel), chosen ? m_variant.chosen : m_variant.idle});
                }
                if (now < 0 || m_rows[now].own >= 0)
                    return false;
                if (m_variant.shared)
                    helpFor(code);
                if (m_variant.menu == PS2X_MENU_MAIN)
                    code({kSetFlags, 0, 0x3F, kScriptChooses});
                if (std::any_of(m_variant.items.begin(), m_variant.items.end(), [](const GameItem &i) { return !i.extras.empty() || !i.values.empty(); }))
                    setValue(kLastValue, 0); // no value to change with left and right
                // On an added row training's own code would forget which rows are greyed.
                bool all = false;
                for (const Row &row : m_rows)
                    if (row.own >= 0 && !m_variant.items[row.own].values.empty())
                    {
                        code({kColor, element(row, kLabel), greyed(row) ? kGreyed : m_variant.idle});
                        all = true;
                    }
                return all;
            }

            // The light on the chosen item's line; false to leave it to the game.
            bool glint(Code &code) const
            {
                const int now = current();
                const bool columns = m_variant.layout == kTwoColumns;
                if (now < 0 || (!columns && m_rows[now].own >= 0))
                    return false;
                const uint32_t line = element(m_rows[now], kLine), light = var(m_variant.glint);
                if (line == kNone)
                    return false;
                code({kParent, light, line});
                if (!columns)
                {
                    code({kPosition, light, static_cast<uint32_t>(-160), 0});
                    code({kSlide, light, 2, 0, static_cast<uint32_t>(-160), 0, 160, 0});
                    return true;
                }
                // Outwards from the middle.
                const uint32_t side = now % 2 == 0 ? static_cast<uint32_t>(-96) : 96u;
                code({kPosition, light, side, 0});
                code({kSlide, light, now % 2 == 0 ? 2u : static_cast<uint32_t>(-2), 0, static_cast<uint32_t>(-96), 0, 96, 0});
                return true;
            }

            bool helpFor(Code &code) const
            {
                const int now = current();
                if (now < 0 || m_rows[now].own >= 0)
                    return false;
                code({kSetShared, m_variant.shared, helpNumber(m_menu, m_rows[now].slot)});
                return true;
            }

            void open(int submenu)
            {
                m_live.pages.push_back({submenu, cursor()});
                const auto rows = rowsOf(submenu, nullptr);
                setCursor(static_cast<uint32_t>(rows.empty() ? kAddedCursor : rows.front().cursor()));
                m_live.revision = 0;
            }

            void goBack(bool all = false)
            {
                while (!m_live.pages.empty())
                {
                    setCursor(m_live.pages.back().cursor);
                    m_live.pages.pop_back();
                    m_live.revision = 0;
                    if (!all)
                        break;
                }
            }

        private:
            static constexpr int kLabel = 0, kHex = 1, kGlow = 2, kLine = 3;
            static constexpr uint32_t kNone = 0xFFFFFFFFu;

            bool panel() const { return m_variant.layout == kPanel; }
            int parts() const { return panel() ? 1 : 4; }
            uint32_t value(uint32_t n) const { return m_memory.get(m_vars + n * 4); }
            void setValue(uint32_t n, uint32_t to) const { m_memory.put(m_vars + n * 4, to); }

            // Whether any mod changes how this menu looks.
            bool changed() const
            {
                return !m_live.pages.empty() || !m_live.originals.empty() ||
                       std::any_of(m_items.begin(), m_items.end(), [](const Item &i)
                                   { return (!i.game && !i.dropped) || !i.hiddenBy.empty() || !i.before.empty() ||
                                            std::any_of(i.texts.begin(), i.texts.end(), [](const TextLayer &t) { return t.hasLabel; }); });
            }

            uint32_t element(const Row &row, int part) const
            {
                if (row.own < 0)
                    return row.pool < static_cast<int>(m_live.pool.size()) ? static_cast<uint32_t>(m_live.pool[row.pool][part]) : kNone;
                const GameItem &item = m_variant.items[row.own];
                const uint8_t own[] = {item.var, item.hex, item.glow, item.line};
                return var(own[part]);
            }

            // Where an element (its number or a variable holding it) is in memory; 0 if nowhere.
            uint32_t address(uint32_t e) const
            {
                if (e == kNone)
                    return 0;
                const uint32_t index = e >= var(0) ? value(e - var(0)) : e;
                const uint32_t elements = m_memory.get(m_context + 8), count = m_memory.get(m_context + 0xC);
                return index < count && count <= 0x1000 ? elements + index * kElementSize : 0;
            }

            // Training's settings: a row that does nothing with the current ones. The game jumps over these to
            // rows by number, which would skip added ones, so the cursor must not get there.
            bool greyed(const Row &row) const
            {
                if (row.own < 0 || m_variant.items[row.own].values.empty())
                    return false;
                const uint32_t at = address(element(row, kLabel));
                return at && m_memory.get(at + kElementColor) == kGreyed;
            }

            void rememberPlaces()
            {
                const auto keep = [&](uint8_t e, uint32_t offset)
                {
                    if (const uint32_t at = e ? address(var(e)) : 0; at && !m_live.places.count(e))
                    {
                        float place = 0;
                        const uint32_t bits = m_memory.get(at + offset);
                        std::memcpy(&place, &bits, 4);
                        m_live.places[e] = static_cast<int>(place);
                    }
                };
                keep(m_variant.container, 0x74); // how far down
                if (panel())
                    for (const GameItem &item : m_variant.items)
                    {
                        keep(item.var, 0x70);
                        for (const uint8_t e : item.extras)
                            keep(e, 0x70);
                    }
            }
            int placeOf(uint8_t e) const
            {
                const auto found = m_live.places.find(e);
                return found == m_live.places.end() ? 0 : found->second;
            }

            // As "set text" (group 1E op 12, sub 2) does it: the element points at the characters.
            void pointText(uint32_t e, uint32_t at) const
            {
                if (const uint32_t where = address(e))
                {
                    m_memory.put(where + 0xD0, at);
                    m_memory.put(where + 4, (m_memory.get(where + 4) & ~0x3Eu) | 4u);
                }
            }

            static std::string padded(const std::string &label, int width)
            {
                return std::string(static_cast<size_t>(std::max<int>(0, width - static_cast<int>(label.size()))), ' ') + label;
            }

            void text(const Row &row) const
            {
                const Item &item = m_items[row.slot];
                std::string label = labelOf(item);
                const bool own = item.game && label == item.label;
                if (row.own >= 0)
                {
                    const GameItem &game = m_variant.items[row.own];
                    if (!game.values.empty())
                    {
                        // The game points at another of these with every value: change the label in all.
                        const size_t width = static_cast<size_t>(m_variant.width);
                        for (const uint32_t offset : game.values)
                        {
                            const uint32_t at = m_live.base + offset;
                            if (own && !m_live.originals.count(offset))
                                continue;
                            auto &original = m_live.originals[offset];
                            if (original.empty())
                                original.assign(reinterpret_cast<const char *>(m_memory.ram + at), width);
                            const std::string words = own ? original : padded(label.substr(0, width), m_variant.width);
                            std::memcpy(m_memory.ram + at, words.data(), width);
                        }
                        return;
                    }
                    if (own)
                        return pointText(element(row, kLabel), m_live.base + game.text);
                    if (!game.extras.empty())
                        label = padded(label, m_variant.width);
                }
                const uint32_t at = textAt(m_menu, row.slot);
                m_memory.text(at, label, kHelpAt);
                pointText(element(row, kLabel), at);
            }

            // What an added row of the hexagon kind needs besides its place.
            void dress(Code &code, const Row &row, uint32_t scale) const
            {
                const uint32_t label = element(row, kLabel), hex = element(row, kHex), glow = element(row, kGlow),
                               line = element(row, kLine);
                code({kPicture, glow, 191, 62, 65, 66});
                code({kParent, glow, hex});
                code({kPosition, glow, 0, static_cast<uint32_t>(-8)});
                code({kBlend, glow, 2});
                code({kPulse, glow, 10, 6, 100, 0, 90, 4, 2});
                code({kHidden, glow});
                code({kPicture, hex, 96, 0, 96, 80});
                code({kColor, hex, 0x80FFFFFFu});
                code({kPicture, line, 192, 0, 64, 16});
                code({kParent, line, hex});
                code({kStretch, line, scale, scale, m_variant.layout == kTwoColumns ? 24u : 1u});
                code({kFont, label, 0});
                code({kColor, label, m_variant.idle});
                code({kTextShadow, label, 1});
                code({kParent, label, line});
            }

            void layoutTwoColumns(Code &code)
            {
                const int count = static_cast<int>(m_rows.size());
                const int own = static_cast<int>(m_variant.items.size());
                const int step = count > 1 ? std::min(32, 288 / (count - 1)) : 32;
                const int top = count < own ? -128 + (own - count) * 16 : -128;
                for (int i = 0; i < count; ++i)
                {
                    const Row &row = m_rows[i];
                    const uint32_t label = element(row, kLabel), hex = element(row, kHex), line = element(row, kLine);
                    if (label == kNone)
                        continue;
                    const bool right = i % 2 == 0;
                    if (row.own < 0)
                    {
                        dress(code, row, 300);
                        code({kParent, hex, var(m_variant.container)});
                    }
                    const int length = static_cast<int>(labelOf(m_items[row.slot]).size());
                    code({kPosition, hex, right ? 40u : static_cast<uint32_t>(-40), static_cast<uint32_t>(top + i * step)});
                    code({kPosition, line, right ? 146u : static_cast<uint32_t>(-146), 6});
                    code({kPosition, label, static_cast<uint32_t>(right ? -80 : 96 - 16 * length), static_cast<uint32_t>(-12)});
                    for (const uint32_t e : {hex, line, label})
                        code({kVisible, e});
                }
            }

            // Every hexagon hangs from the one below it, the last one from the container.
            void layoutHexList(Code &code)
            {
                constexpr int kStep = 28, kLowest = 316, kTop = 72, kSmallest = 14;
                const int count = static_cast<int>(m_rows.size());
                const int own = static_cast<int>(m_variant.items.size());
                const int middle = placeOf(m_variant.container);
                int top = middle - kStep * own; // where the game has its first one
                int step = kStep;
                if (count > own)
                {
                    step = std::clamp((kLowest - top) / (count - 1), 18, kStep);
                    top = std::min(top, std::max(kTop, kLowest - step * (count - 1)));
                    step = std::clamp((kLowest - top) / (count - 1), kSmallest, step);
                }
                for (int i = count - 1; i >= 0; --i)
                {
                    const Row &row = m_rows[i];
                    const uint32_t label = element(row, kLabel), hex = element(row, kHex), line = element(row, kLine);
                    if (row.own < 0)
                    {
                        dress(code, row, 500);
                        code({kPosition, line, 208, 6});
                        code({kPosition, label, static_cast<uint32_t>(-144), static_cast<uint32_t>(-12)});
                        for (const uint32_t e : {hex, line, label})
                            code({kVisible, e});
                    }
                    const bool last = i == count - 1;
                    code({kParent, hex, last ? var(m_variant.container) : element(m_rows[i + 1], kHex)});
                    code({kPosition, hex, 0, static_cast<uint32_t>(last ? top + step * (count - 1) - middle : -step)});
                }
            }

            void layoutPanel(Code &code, bool creating)
            {
                constexpr int kStep = 18, kWidest = 600;
                const int count = static_cast<int>(m_rows.size());
                const int frame = m_variant.boxH - kStep * m_variant.lines;
                const int step = count > 0 ? std::min(kStep, (m_variant.lowest - m_variant.highest - frame) / count) : kStep;
                const int height = frame + step * count;
                const int top = m_variant.boxY - m_variant.boxH / 2;
                const int up = std::max(0, top + height - m_variant.lowest);
                if (m_variant.box)
                {
                    int width = m_variant.boxW;
                    for (const Row &row : m_rows)
                        width = std::max(width, std::min(kWidest, 32 + 16 * static_cast<int>(labelOf(m_items[row.slot]).size())));
                    code({kPosition, var(m_variant.box), 320, static_cast<uint32_t>(top - up + height / 2)});
                    code({kPicture, var(m_variant.box), 0, 0, static_cast<uint32_t>(width), static_cast<uint32_t>(height)});
                    if (!creating)
                    {
                        title();
                        code({kTextCentre, var(kScratch), 0, var(m_variant.title)});
                        code({kPosition, var(m_variant.title), var(kScratch), static_cast<uint32_t>(m_variant.titleY - up)});
                    }
                }
                for (int i = 0; i < count; ++i)
                {
                    const Row &row = m_rows[i];
                    const uint32_t label = element(row, kLabel);
                    const uint32_t y = static_cast<uint32_t>(m_variant.first - up + i * step);
                    if (row.own >= 0 && (!m_variant.items[row.own].extras.empty() || !m_variant.items[row.own].values.empty()))
                    {
                        const GameItem &item = m_variant.items[row.own];
                        code({kPosition, label, static_cast<uint32_t>(placeOf(item.var)), y});
                        for (const uint8_t e : item.extras)
                            code({kPosition, var(e), static_cast<uint32_t>(placeOf(e)), y});
                        continue;
                    }
                    if (row.own < 0)
                    {
                        code({kFont, label, 0});
                        code({kColor, label, m_variant.idle});
                        code({kTextShadow, label, 1});
                    }
                    code({kTextCentre, var(kScratch), 0, label});
                    code({kPosition, label, var(kScratch), y});
                    code({kVisible, label});
                }
            }

            // The submenu's name in place of the panel's own.
            void title()
            {
                const uint32_t at = address(var(m_variant.title));
                if (!at || (m_live.pages.empty() && !m_live.title[0]))
                    return; // it still has its own
                if (!m_live.title[0])
                    m_live.title = {m_memory.get(at + 0xD0), m_memory.get(at + 4)};
                if (m_live.pages.empty())
                {
                    m_memory.put(at + 0xD0, m_live.title[0]);
                    m_memory.put(at + 4, m_live.title[1]);
                    return;
                }
                const uint32_t words = textAt(m_menu, -1);
                m_memory.text(words, s_menus[m_menu].title, kHelpAt);
                pointText(var(m_variant.title), words);
            }

            const Memory &m_memory;
            size_t m_index;
            const Variant &m_variant;
            Live &m_live;
            uint32_t m_context, m_vars;
            int m_menu;
            std::vector<Item> &m_items;
            int m_last;
            std::vector<Row> m_rows;
        };

        uint64_t hash(const uint8_t *data, uint32_t size)
        {
            uint64_t h = 0xCBF29CE484222325ull;
            for (uint32_t i = 0; i < size; ++i)
                h = (h ^ data[i]) * 0x100000001B3ull;
            return h;
        }

        // Tells the mods an item was chosen, in order, until one deals with it. submenu: the one to open, if any.
        int ask(std::unique_lock<std::recursive_mutex> &lock, int menu, int slot, const Invoke &invoke, int &submenu)
        {
            submenu = 0;
            const auto selects = (*itemsOf(menu))[slot].selects;
            for (const auto &select : selects)
            {
                if (select.submenu)
                {
                    submenu = select.submenu;
                    return PS2X_MENU_STAY;
                }
                lock.unlock(); // the mod may change the menu
                const int answer = invoke(select.layer, select.fn, menu, slot + 1, select.user);
                lock.lock();
                if (answer != PS2X_MENU_DEFAULT)
                    return answer;
            }
            return PS2X_MENU_DEFAULT;
        }

        // What a choice comes to.
        enum Outcome
        {
            kGame,   // the game does what it always does
            kStayed, // dealt with
            kResume  // the pause menu closes
        };
        Outcome choose(std::unique_lock<std::recursive_mutex> &lock, const Memory &memory, size_t index, Live &live, const Invoke &invoke)
        {
            Maker maker(memory, index, live);
            const int now = maker.current();
            if (now < 0)
                return kGame;
            const Row row = maker.rows()[now];
            if ((*itemsOf(maker.menu()))[row.slot].back)
            {
                maker.goBack();
                return kStayed;
            }
            int submenu = 0;
            const int answer = ask(lock, maker.menu(), row.slot, invoke, submenu);
            if (submenu)
                maker.open(submenu);
            else if (answer == PS2X_MENU_CLOSE)
            {
                if (table()[index].resume)
                    return kResume;
                maker.goBack(true);
            }
            else if (answer == PS2X_MENU_DEFAULT && row.own >= 0)
                return kGame;
            return kStayed;
        }

        void addSelect(Item &item, const SelectLayer &select)
        {
            item.selects.push_back(select);
            std::stable_sort(item.selects.begin(), item.selects.end(), [](const SelectLayer &a, const SelectLayer &b) { return a.layer < b.layer; });
        }

        template <typename T>
        void dropFrom(std::vector<T> &list, size_t layer)
        {
            list.erase(std::remove_if(list.begin(), list.end(), [&](const T &entry) { return entry.layer == layer; }), list.end());
        }
    }

    int add(size_t layer, int menu, const char *label, const char *help, ps2x_menu_fn fn, void *user)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        auto *items = itemsOf(menu);
        if (!items || !label || !*label || items->size() >= kMaxItems)
            return 0;
        Item item;
        item.owner = layer;
        item.label = clean(label, kMaxLabel);
        item.help = clean(help, kMaxHelp);
        if (fn)
            item.selects.push_back({layer, fn, user, 0});
        items->push_back(std::move(item));
        ++s_revision;
        return static_cast<int>(items->size());
    }

    int find(int menu, const char *label)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const auto *items = itemsOf(menu);
        if (items && label)
            for (size_t i = 0; i < items->size(); ++i)
                if (!(*items)[i].dropped && (*items)[i].label == label)
                    return static_cast<int>(i + 1);
        return 0;
    }

    bool setText(size_t layer, int menu, int number, const char *label, const char *help)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Item *item = itemAt(menu, number);
        if (!item)
            return false;
        dropFrom(item->texts, layer);
        ++item->helpChanges;
        if (label || help)
            item->texts.push_back({layer, label != nullptr, help != nullptr, clean(label, kMaxLabel), clean(help, kMaxHelp)});
        // Mods load in order; the later one's text shows.
        std::stable_sort(item->texts.begin(), item->texts.end(), [](const TextLayer &a, const TextLayer &b) { return a.layer < b.layer; });
        ++s_revision;
        return true;
    }

    bool show(size_t layer, int menu, int number, bool visible)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Item *item = itemAt(menu, number);
        if (!item)
            return false;
        auto &hidden = item->hiddenBy;
        hidden.erase(std::remove(hidden.begin(), hidden.end(), layer), hidden.end());
        if (!visible)
            hidden.push_back(layer);
        ++s_revision;
        return true;
    }

    bool place(size_t layer, int menu, int number, int before)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Item *item = itemAt(menu, number);
        if (!item || (before != 0 && !itemAt(menu, before)) || before == number)
            return false;
        auto &list = item->before;
        list.erase(std::remove_if(list.begin(), list.end(), [&](const auto &entry) { return entry.first == layer; }), list.end());
        list.push_back({layer, before});
        std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        ++s_revision;
        return true;
    }

    bool onSelect(size_t layer, int menu, int number, ps2x_menu_fn fn, void *user)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Item *item = itemAt(menu, number);
        if (!item)
            return false;
        dropFrom(item->selects, layer);
        if (fn)
            addSelect(*item, {layer, fn, user, 0});
        return true;
    }

    int create(const char *name, const char *title)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!name || !*name)
            return 0;
        int number = kFirstSubmenu;
        for (const auto &[menu, made] : s_menus)
            if (menu >= kFirstSubmenu)
            {
                if (made.name == name)
                    return menu;
                number = menu + 1;
            }
        Menu made;
        made.name = name;
        made.title = clean(title && *title ? title : name, kMaxLabel);
        Item back;
        back.back = true;
        back.owner = static_cast<size_t>(-1);
        back.label = "BACK";
        back.help = "Return to the menu before";
        made.items.push_back(std::move(back));
        s_menus.emplace(number, std::move(made));
        return number;
    }

    bool link(size_t layer, int menu, int number, int submenu)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Item *item = itemAt(menu, number);
        if (!item || isPictures(menu) || (submenu != 0 && (submenu < kFirstSubmenu || !s_menus.count(submenu))))
            return false;
        dropFrom(item->selects, layer);
        if (submenu)
            addSelect(*item, {layer, nullptr, nullptr, submenu});
        return true;
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        for (auto &[number, menu] : s_menus)
            for (Item &item : menu.items)
            {
                if (!item.game && item.owner == layer)
                    item.dropped = true; // numbers of later items stay valid
                dropFrom(item.texts, layer);
                dropFrom(item.selects, layer);
                item.hiddenBy.erase(std::remove(item.hiddenBy.begin(), item.hiddenBy.end(), layer), item.hiddenBy.end());
                item.before.erase(std::remove_if(item.before.begin(), item.before.end(), [&](const auto &entry) { return entry.first == layer; }),
                                  item.before.end());
            }
        ++s_revision;
    }

    void reset()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_menus.clear();
        s_live.clear();
        s_texts.clear();
        ++s_revision;
    }

    size_t variants() { return table().size(); }

    int variantMenu(size_t variant) { return variant < table().size() ? table()[variant].menu : 0; }

    std::vector<std::string> labels(size_t variant)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        std::vector<std::string> out;
        if (variant < table().size())
            for (const Row &row : rowsOf(table()[variant].menu, &table()[variant]))
                out.push_back(labelOf((*itemsOf(table()[variant].menu))[row.slot]));
        return out;
    }

    std::vector<std::string> submenuLabels(int submenu)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        std::vector<std::string> out;
        if (submenu >= kFirstSubmenu && s_menus.count(submenu))
            for (const Row &row : rowsOf(submenu, nullptr))
                out.push_back(labelOf((*itemsOf(submenu))[row.slot]));
        return out;
    }

    std::vector<Shown> shown(int menu)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        std::vector<Shown> out;
        if (itemsOf(menu))
            for (const Row &row : rowsOf(menu, nullptr))
                out.push_back({row.slot + 1, row.own});
        return out;
    }

    bool exists(int menu, int item)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        return itemAt(menu, item) != nullptr;
    }

    std::string label(int menu, int item)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Item *const found = itemAt(menu, item);
        return found ? labelOf(*found) : std::string();
    }

    uint32_t revision()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        return s_revision;
    }

    int choose(int menu, int item, const Invoke &invoke)
    {
        std::unique_lock<std::recursive_mutex> lock(s_lock);
        int submenu = 0;
        return itemAt(menu, item) ? ask(lock, menu, item - 1, invoke, submenu) : PS2X_MENU_DEFAULT;
    }

    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, size_t index)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (index >= table().size() || ramSize < kArenaEnd || stub(table().size(), static_cast<Role>(0)) > kSetup)
            return false;
        const Memory memory{ram, ramSize};
        const Variant &variant = table()[index];
        base &= 0x1FFFFFFFu;
        if (!memory.fits(base, kScripts[static_cast<size_t>(variant.script)].size))
            return false;
        const auto expected = [&](int role) -> uint32_t
        {
            switch (role)
            {
            case kCreate:
                return variant.sizes[kCreate] == 4 ? kReturn : 0;
            case kShow:
            case kHide:
                return kReturn;
            case kUp:
                return op(0x23, 0x02);
            case kDown:
                return op(0x23, 0x01);
            case kDraw:
                return variant.layout == kPanel ? kColor : kPicture;
            default:
                return 0;
            }
        };
        for (int role = 0; role < kRoles; ++role)
            if (variant.offsets[role] && expected(role) && memory.get(base + variant.offsets[role]) != expected(role))
                return false;

        Live live;
        live.base = base;
        live.revision = 0;
        for (int i = 0; i < kRoles; ++i)
        {
            const Role role = static_cast<Role>(i);
            const uint32_t offset = variant.offsets[role];
            if (!offset)
                continue;
            const uint32_t at = base + offset;
            live.first[role] = memory.get(at);
            // What the game's own instruction does, then on to where it would go on.
            Code code;
            if (role == kUp || role == kDown)
            {
                // The sound, then the drawing: past the game's own wrapping round.
                for (uint32_t word = 0; word < 16; word += 4)
                    code({memory.get(at + 12 + word)});
                code({kJump, memory.get(at + 12 + 16 + 4)});
            }
            else
            {
                const uint32_t bytes = variant.sizes[role];
                for (uint32_t word = 0; word < bytes; word += 4)
                    code({memory.get(at + word)});
                if (live.first[role] != kReturn)
                    code({kJump, offset + bytes});
            }
            std::memcpy(ram + stub(index, role), code.words.data(), code.words.size() * 4);
        }
        for (int i = 0; i < kRoles; ++i)
            if (variant.offsets[i])
                memory.put(base + variant.offsets[i], ourOp(kHook, index, static_cast<uint8_t>(i)));
        if (variant.setup && memory.get(base + variant.setup) == kCall)
        {
            // The pause panels have room for 20 elements; make it 48.
            const uint32_t setup[] = {op(0x1D, 0x00, 0x10), op(0x1D, 0x01, 48), op(0x1D, 0x04), kReturn};
            std::memcpy(ram + kSetup, setup, sizeof setup);
            memory.put(base + variant.setup + 4, kSetup - base);
        }
        s_live[index] = std::move(live);
        return true;
    }

    void attachHelp(uint8_t *ram, uint32_t ramSize, uint32_t base, size_t window)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        const uint32_t at = (base & 0x1FFFFFFFu) + kHelpWindows[window].at;
        Code code;
        for (uint32_t word = 0; word < 16; word += 4)
            code({memory.get(at + word)});
        code({kJump, kHelpWindows[window].at + 16});
        std::memcpy(ram + kHelpStubs + window * 0x40, code.words.data(), code.words.size() * 4);
        memory.put(at, ourOp(kHelpHook, window, 0));
    }

    bool patchScript(uint8_t *ram, uint32_t ramSize, uint32_t address, uint32_t size)
    {
        const Memory memory{ram, ramSize};
        address &= 0x1FFFFFFFu;
        const auto script = std::find_if(kScripts.begin(), kScripts.end(), [&](const Script &known) { return known.size == size; });
        if (script == kScripts.end() || !memory.fits(address, size) || hash(ram + address, size) != script->hash)
            return false;
        const int number = static_cast<int>(script - kScripts.begin());
        bool any = false;
        for (size_t i = 0; i < table().size(); ++i)
            if (table()[i].script == number)
                any = attach(ram, ramSize, address, i) || any;
        for (size_t i = 0; i < kHelpWindows.size(); ++i)
            if (kHelpWindows[i].script == number)
                attachHelp(ram, ramSize, address, i);
        if (any)
            std::cerr << "[menus] " << script->name << " menus ready for mods" << std::endl;
        return any;
    }

    void newFrame()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        ++s_frame;
    }

    bool startStopped(uint8_t *ram, uint32_t ramSize, uint32_t player, const Invoke &invoke)
    {
        std::unique_lock<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        const uint32_t pad = memory.get(player + 4) & 0xFFFFu;
        if (pad > 1 || (memory.get(kSession) & kScriptChooses) || memory.get(kSession + kPhase) != 0 ||
            !(memory.get(kPads + pad * kPadSize + kPressed) & kStartOrCross))
            return false;
        for (auto &[index, live] : s_live)
        {
            if (table()[index].menu != PS2X_MENU_MAIN || live.lastFrame + 2 < s_frame)
                continue;
            // The game asks for each player, and can see one press at two frames in a row.
            if (live.lastStop && live.lastStop + 4 >= s_frame)
                return true;
            if (choose(lock, memory, index, live, invoke) == kGame)
                return false;
            live.sound = kChosenSound;
            live.lastStop = s_frame;
            return true;
        }
        return false;
    }

    namespace
    {
        // A help window is about to choose the text for a number: ours, or one of the game's a mod changed.
        uint32_t runHelp(const Memory &memory, uint32_t pc, size_t index)
        {
            if (index >= kHelpWindows.size())
                return 0;
            const HelpWindow &window = kHelpWindows[index];
            const uint32_t stubAt = kHelpStubs + static_cast<uint32_t>(index) * 0x40u, base = pc - window.at;
            const uint32_t number = memory.get(memory.get(memory.get(kCurrentContext)) + window.number * 4u);
            std::string words;
            uint32_t at = 0;
            const auto use = [&](int menu, size_t slot)
            {
                const auto &items = *itemsOf(menu);
                if (slot < items.size() && helpOf(items[slot], words))
                {
                    at = textAt(menu, static_cast<int>(slot)) + kHelpAt;
                    memory.text(at, words, kMaxHelp + 1);
                }
            };
            if (number >= kOurHelp && number < kOurHelp + kMaxTexts * 2)
            {
                for (const auto &[item, text] : s_texts)
                    if (text == (number - kOurHelp) / 2 && item.second >= 0)
                        use(item.first, static_cast<size_t>(item.second));
            }
            else
                for (const Variant &variant : table())
                    if (variant.window == static_cast<int>(index))
                        for (const GameItem &own : variant.items)
                            if (std::find(own.help.begin(), own.help.end(), number) != own.help.end())
                                if (const int slot = find(variant.menu, own.label); slot > 0)
                                    use(variant.menu, static_cast<size_t>(slot - 1));
            if (!at)
                return stubAt;
            Code code;
            code({kSetText, var(window.element), at - base});
            if (window.back)
                code({kJump, window.back});
            else
                code({kReturn});
            const uint32_t made = emit(memory, code);
            return made ? made : stubAt;
        }
    }

    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc, const Invoke &invoke)
    {
        std::unique_lock<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        const uint32_t word = memory.get(pc);
        const OurOp what = static_cast<OurOp>((word >> 8) & 0xFF);
        const size_t index = (word >> 16) & 0xFF;
        const uint8_t last = static_cast<uint8_t>(word >> 24);
        if ((word & 0xFF) == kOurs && what == kHelpHook)
            return runHelp(memory, pc & 0x1FFFFFFFu, index);
        const auto found = s_live.find(index);
        if ((word & 0xFF) != kOurs || found == s_live.end())
        {
            std::cerr << "[menus] unknown instruction 0x" << std::hex << word << " at 0x" << pc << std::dec << std::endl;
            return 0;
        }
        Live &live = found->second;
        const Variant &variant = table()[index];
        live.context = memory.get(kCurrentContext); // the script running now is the menu's own
        const uint32_t sound = variant.layout == kPanel ? 6u : kChosenSound;

        if (what == kKeepNew)
        {
            const size_t place = memory.get(pc + 4);
            const int32_t element = static_cast<int32_t>(memory.get(memory.get(live.context) + kNew * 4));
            if (last == 0 && place == live.pool.size() && !live.full)
                live.pool.push_back({-1, -1, -1, -1});
            if (place < live.pool.size())
                live.pool[place][last & 3] = element;
            if (element < 0 && !live.full)
            {
                live.full = true; // until the menu is made anew
                live.pool.resize(std::min(place, live.pool.size()));
                std::cerr << "[menus] the menu has no room for more items" << std::endl;
            }
            return pc + 8;
        }

        const Role role = static_cast<Role>(last);
        if (role >= kRoles)
            return 0;
        if (what == kHook && role == kCreate)
        {
            live.pool.clear();
            live.hidden.clear();
            live.places.clear();
            live.title = {};
            live.full = live.touched = false;
        }
        if (what == kHook && (role == kCreate || role == kShow))
            live.pages.clear();
        Code code;
        const auto finish = [&]() -> uint32_t
        {
            code({kJump, stub(index, role) - live.base});
            const uint32_t at = emit(memory, code);
            return at ? at : stub(index, role);
        };
        const auto leave = [&]() -> uint32_t // like finish, without what the game has there
        {
            const uint32_t at = emit(memory, code);
            return at ? at : stub(index, role);
        };

        if (role == kUp || role == kDown)
        {
            Maker(memory, index, live).move(role == kUp ? -1 : 1);
            return stub(index, role);
        }
        if (role == kConfirm)
        {
            switch (choose(lock, memory, index, live, invoke))
            {
            case kGame:
                return stub(index, role);
            case kResume:
                code({kJump, variant.resume});
                return leave();
            default:
                code({kSound, sound, 0x3Fu, 0, kJump, variant.back});
                return leave();
            }
        }
        if (role == kStartAt || role == kStartAtToo)
        {
            code({kSetShared, 11, static_cast<uint32_t>(variant.from[0]), kSetShared, 12, static_cast<uint32_t>(variant.from[1])});
            return finish();
        }
        if (role == kHide || role == kClose)
        {
            const Maker maker(memory, index, live);
            role == kHide ? maker.hide(code) : maker.close(code);
            return finish();
        }
        if (role == kHelpFor)
        {
            if (!Maker(memory, index, live).helpFor(code))
                return stub(index, role);
            code({kReturn});
            return leave();
        }
        if (role == kGlint)
        {
            if (!Maker(memory, index, live).glint(code))
                return stub(index, role);
            code({kReturn});
            return leave();
        }

        if (role == kTick && what == kHook)
        {
            live.lastFrame = s_frame;
            if (!live.pages.empty() && pressed(memory, kTriangle))
            {
                Maker(memory, index, live).goBack();
                swallow(memory, kTriangle);
                live.sound = kBackSound;
            }
            if (!variant.offsets[kConfirm] && pressed(memory, kCross) && choose(lock, memory, index, live, invoke) != kGame)
            {
                swallow(memory, kCross);
                live.sound = sound;
            }
            if (live.sound)
                code({kSound, live.sound, 0x3F, 0});
            live.sound = 0;
        }
        // The rest needs every row to exist: make the missing ones, then come back here.
        const bool changed = live.revision != s_revision;
        if (role == kTick && !changed)
            return code.words.empty() ? stub(index, role) : finish();
        Maker maker(memory, index, live);
        if (what == kHook && maker.create(code))
        {
            code({ourOp(kGoOn, index, last)});
            return leave();
        }
        if (role != kDraw || changed)
            maker.layout(code, role == kCreate);
        if (role == kDraw && maker.draw(code))
        {
            code({kReturn});
            return leave();
        }
        if (role == kTick)
        {
            code({kCall, variant.offsets[kDraw]});
            if (variant.offsets[kGlint])
                code({kCall, variant.offsets[kGlint]});
        }
        return finish();
    }
}
