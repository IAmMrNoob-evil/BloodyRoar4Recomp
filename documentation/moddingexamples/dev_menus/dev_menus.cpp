/* Developer menus: opens the test menus that are still in Bloody Roar 4's code but that nothing starts. The names
 * are the game's own (from its START MENU). Nothing in them is fixed or added; this only opens them.
 *
 * The game's main loop runs one "SYS MODE" after the other. Mode 12, TEST, runs the "SUB MODE" that is set: one
 * for each of these. ISSHI (1) and TOMO (4) are left out: their code was emptied, they return at once.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

/* Where the game keeps these. */
constexpr uint32_t SysMode = 0x003EE764, SubMode = 0x003EE768;
constexpr int SysStory = 5; /* its code goes straight to START_SESSION_FIRST */
constexpr int SysTest = 12;
constexpr uint32_t SessionFlags = 0x003FEED0; /* 1: the main menu starts nothing */
constexpr uint32_t SessionMode = 0x003FEEE0, SessionFade = 0x003FFE80, FirstSide = 0x003FEF74;
constexpr uint32_t PadPressed = 0x003EE150, PadsHeld = 0x003EE27C;
constexpr int Cross = 0x40;
constexpr uint32_t DebugSetting = 0x003EFCA0; /* "DEBUG %d" in the game's GAME MENU 1; 16 bits */

/* The game's functions this looks at. */
constexpr uint32_t UpdateSide = 0x00140B10; /* every frame for both sides; in the main menu it starts the mode on cross */
constexpr uint32_t Fumi = 0x001A2870;       /* only opens while a button is held */
constexpr uint32_t SetDisplay = 0x00108738; /* the first call in START MENU's code and in a session's */
constexpr uint32_t AfterSessionCall = 0x00101928, StartMenuAfterCall = 0x00100714, MainLoopNext = 0x001005E4;

constexpr int StartMenu = 100;
static int toOpen = -1; /* the sub mode to open, once; StartMenu for that one */
static bool openingStartMenu = false;
static bool debug = false;

struct Tool { const char *name; int sub; };
static const Tool tools[] = {
    {"START MENU", StartMenu}, {"OCHI", 0}, {"SAHO", 2}, {"FUMI", 3}, {"TAGA", 5}, {"MODEL", 6}, {"MOTION", 7},
    {"WORLD", 8}, {"TXD", 9}, {"MAKE TXD", 10}, {"GAME", 11}, {"DEMO", 12}, {"ETC", 13},
};

/* Leaves the main menu the way choosing a mode does, but for another SYS MODE. */
static void openTool(Call &call)
{
    if (toOpen < 0 || (call.arg1 & 0xFFFFFFF) != FirstSide)
        return;
    openingStartMenu = toOpen == StartMenu;
    memory.write<int>(SysMode, openingStartMenu ? SysStory : SysTest);
    memory.write<int>(SubMode, openingStartMenu ? 0 : toOpen);
    memory.write<int>(SessionMode, static_cast<int>(Mode::Versus));
    memory.write<int>(SessionFade, 0);
    memory.write<int>(SessionFlags, memory.read<int>(SessionFlags) & ~1);
    memory.write<int>(PadPressed, memory.read<int>(PadPressed) | Cross);
    toOpen = -1;
}

/* START MENU's code (0x1006F8) is never called and so is no function of its own here. It starts with this call, just
 * like the session the main loop is about to run: undo the session's first steps, do START MENU's, and let the call
 * return into it. When it ends, the main loop goes on with the SYS MODE chosen there. */
static void turnIntoStartMenu(Call &call)
{
    if (!openingStartMenu || call.returnsTo != AfterSessionCall)
        return;
    openingStartMenu = false;
    const uint32_t stack = call.stack;
    const uint64_t s0 = memory.read<uint64_t>(stack), s1 = memory.read<uint64_t>(stack + 0x08);
    /* Both reserve 0x50 bytes of stack. */
    memory.write<uint64_t>(stack + 0x30, s0);
    memory.write<uint64_t>(stack + 0x38, s1);
    memory.write<uint64_t>(stack + 0x40, MainLoopNext);
    memory.write<int>(stack + 0x1C, 0);
    call.setReg(16, s0); /* the registers s0 and s1 */
    call.setReg(17, s1);
    call.arg1 = 3;
    call.returnsTo = StartMenuAfterCall;
    print("opening START MENU");
}

void start()
{
    Menu menu = menus.main.addSubmenu("DEV MENUS");
    for (const Tool &tool : tools)
        menu.add(tool.name, [tool] { toOpen = tool.sub; });
    menu.add("DEBUG 0", [](Item item) {
        debug = !debug;
        memory.write<int16_t>(DebugSetting, debug);
        item.rename(debug ? "DEBUG 1" : "DEBUG 0");
    });

    hooks.before(UpdateSide, openTool);
    hooks.before(SetDisplay, turnIntoStartMenu);
    hooks.before(Fumi, [] { memory.write<int>(PadsHeld, memory.read<int>(PadsHeld) | 4); });
}
