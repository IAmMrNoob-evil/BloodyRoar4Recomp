/* Developer menus, fixed: a copy of the mod dev_menus whose viewers work. Everything here is done from outside while
 * the game runs; the game's code and files stay as they are. dev_menus is the same without the fixes.
 *
 * What was wrong: on the makers' machines every file was loose. The finished disc has them only inside .FPK packs, and
 * the disc search repeats forever when a file is not there. So here
 *  - the pack with the chosen character or stage is opened before the viewer asks for its files, and
 *  - a file that is in no open pack does not exist, instead of being searched for. The makers' code handles that.
 *  - MODEL draws characters the way fights do, or they are black, and
 *  - SAHO's "/chr/cmn/1100" is found as "chr/cmn/1100".
 * All only for what was opened from this mod's menu.
 *
 * SELECT goes back to the main menu from everything here. What it did before (the viewers' next page of values, one
 * frame further in the debug pause) is on R3, pressing the right stick.
 *
 * DEBUG 1 turns on the makers' DEBUG PAUSE menu on START, in the fight GAME starts (START also opens its pages).
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <array>
#include <format>

/* ---- where the game keeps things ---- */

constexpr uint32_t SysMode = 0x003EE764, SubMode = 0x003EE768;
constexpr int SysTitle = 3; /* title screen and main menu */
constexpr int SysStory = 5; /* its code goes straight to START_SESSION_FIRST */
constexpr int SysTest = 12;
constexpr uint32_t LoopState = 0x003EE76C;    /* the tools' loops all end when it is below 0 */
constexpr uint32_t SessionFlags = 0x003FEED0; /* 1: the main menu starts nothing */
constexpr uint32_t SessionMode = 0x003FEEE0, SessionFade = 0x003FFE80, FirstSide = 0x003FEF74;

constexpr uint32_t PadPressed = 0x003EE150, PadsHeld = 0x003EE27C, AllPadsPressed = 0x003EE280;
constexpr uint32_t PadSize = 0x4C;
constexpr uint32_t PadRepeated = 8; /* from the PRESSED word: the same, again and again while held */
constexpr int Cross = 0x40, Select = 0x100, R3 = 0x400, Start = 0x800;

constexpr uint32_t DebugSetting = 0x003EFCA0; /* "DEBUG %d" in the game's GAME MENU 1; 16 bits */
constexpr uint32_t DebugPause = 0x003EFDE0;   /* 16 bits each: stops the game, open, frame step; at 0xC its object */
/* What VIEWER MENU leaves behind, 16 bits each: class (1 chr, 2 stg), type, number, body, sub, motion type */
constexpr uint32_t ViewChoice = 0x003EFCF6;
constexpr uint32_t PacksOpen = 0x002FD8F4, ModelKind = 0x002FD8F8, ModelDrawing = 0x002FD900;
constexpr uint32_t CharacterNames = 0x002FE600, StageNames = 0x002FE660; /* pointers to "cmn", "ali", ... */
constexpr int CharacterCount = 23, StageCount = 12;

/* ---- the game's functions this looks at ---- */

constexpr uint32_t UpdateSide = 0x00140B10; /* every frame for both sides; in the main menu it starts the mode on cross */
constexpr uint32_t Fumi = 0x001A2870;       /* only opens while a button is held */
constexpr uint32_t Saho = 0x00195B20;
constexpr uint32_t SetDisplay = 0x00108738; /* the first call in START MENU's code and in a session's */
constexpr uint32_t AfterSessionCall = 0x00101928, StartMenuAfterCall = 0x00100714, MainLoopNext = 0x001005E4;
constexpr uint32_t FindInPacks = 0x0010CAD8; /* (name) */
constexpr uint32_t ViewerLoad = 0x00156AE0;  /* (viewer: 0 model, 1 motion, 2 world, 3 txd, 4 make txd) */
constexpr uint32_t OpenPack = 0x0010C5A0;    /* (name, 1): the files in it are found from then on */
constexpr uint32_t ClosePack = 0x0010C818;   /* (its number, from 1): the last one opened */
constexpr uint32_t DiscSize = 0x0010A6F8;    /* (name): size of a loose file on the disc */
constexpr uint32_t HostSize = 0x00109460;    /* the same on a makers' machine */
constexpr uint32_t SetDrawing = 0x0015D7D0;  /* (0x200: characters drawn and lit as in a fight) */
constexpr uint32_t ResetSides = 0x00131BB0;
constexpr uint32_t ReadPads = 0x00106CB8;
constexpr uint32_t PauseCheck = 0x00107A40; /* most tools ask it too, and end when it says -1 */
constexpr uint32_t GameMenu = 0x0013B578;   /* the second halves of tools, not wanted once SELECT was pressed */
constexpr uint32_t Viewer = 0x001574A0, DebugFight = 0x00157778, SoundMenu2 = 0x0021BE60;
constexpr uint32_t EndAllTasks = 0x00104F60; /* only FUMI does this, and the one that starts the main menu's modes goes too */
constexpr uint32_t Intro = 0x002191A0;       /* the main loop goes there after a tool, and from there to the title */

/* ---- opening the tools ---- */

constexpr int StartMenu = 100;
static int toOpen = -1; /* the sub mode to open, once; StartMenu for that one */
static bool openingStartMenu = false;
static int opened = 0; /* the SYS MODE of what was opened from this menu, while it runs */
static bool debug = false;

struct Tool { const char *name; int sub; };
static const Tool tools[] = {
    {"START MENU", StartMenu}, {"OCHI", 0}, {"SAHO", 2}, {"FUMI", 3}, {"TAGA", 5}, {"MODEL", 6}, {"MOTION", 7},
    {"WORLD", 8}, {"TXD", 9}, {"MAKE TXD", 10}, {"GAME", 11}, {"DEMO", 12}, {"ETC", 13},
};

/* Leaves the main menu the way choosing a mode does, but for another SYS MODE. */
static void openTool(Call &call)
{
    if (toOpen < 0 && opened && memory.read<int>(SysMode) != opened)
        opened = 0; /* the game went on to something else */
    if (toOpen < 0 || (call.arg1 & 0xFFFFFFF) != FirstSide)
        return;
    openingStartMenu = toOpen == StartMenu;
    opened = openingStartMenu ? SysStory : SysTest;
    memory.write<int>(SysMode, opened);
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

/* ---- opening the packs with the files a tool wants ---- */

static std::vector<std::string> packs;
static size_t nextPack = 0;
static uint32_t packReturnsTo = 0; /* where OpenPack goes back to, when this mod called it */
static int mounted = 0;            /* packs this mod opened and has not closed */
static uint64_t keptArg1, keptReturnsTo, keptStack;

static void addPack(bool stage, int type, int hundreds)
{
    if (type < 0 || type >= (stage ? StageCount : CharacterCount) || packs.size() == 8)
        return;
    const std::string name = memory.text(memory.read<uint32_t>((stage ? StageNames : CharacterNames) + 4 * type), 3);
    const std::string pack = std::format("fpack/{}/{}/{:02}00.fpk", stage ? "stg" : "chr", name, hundreds);
    if (std::find(packs.begin(), packs.end(), pack) == packs.end())
        packs.push_back(pack);
}

/* Runs OpenPack for each pack first: skipping the function at entry "returns" into OpenPack, which returns into
 * entry again. */
static void openPacksBefore(Call &call, uint32_t entry)
{
    if (nextPack == 0)
    {
        keptArg1 = call.reg(4);
        keptReturnsTo = call.reg(31);
        keptStack = call.reg(29);
    }
    if (nextPack < packs.size())
    {
        const uint32_t text = static_cast<uint32_t>(keptStack) - 0x100;
        std::array<char, 64> name{};
        packs[nextPack].copy(name.data(), name.size() - 1);
        print(packs[nextPack++]);
        memory.write(text, name);
        call.stack = text;
        call.arg1 = text;
        call.arg2 = 1;
        call.returnsTo = OpenPack;
        packReturnsTo = entry;
        ++mounted;
        call.skip();
        return;
    }
    packs.clear();
    nextPack = 0;
    call.setReg(29, keptStack);
    call.setReg(31, keptReturnsTo);
    call.setReg(4, keptArg1);
}

static void beforeViewerLoad(Call &call)
{
    if (!opened)
        return;
    if (packs.empty())
    {
        const int viewer = call.arg1;
        const auto [kind, type, number, body, sub, motionType] = memory.read<std::array<int16_t, 6>>(ViewChoice);
        /* File 0110 is in pack 0100; a stage has everything in 0000. */
        if (kind == 1)
            addPack(false, type, (body + number / 100) % 100);
        else if (kind == 2)
            addPack(true, type, 0);
        /* MODEL and MOTION also want the moves; those are with the beast. */
        if (kind == 1 && !packs.empty() && (viewer == 0 || viewer == 1))
        {
            addPack(false, viewer == 1 ? motionType : type, 10);
            addPack(false, 0, 0); /* moves everyone has */
        }
    }
    openPacksBefore(call, ViewerLoad);
}

/* SAHO, the "effect view", wants the picture every effect uses. */
static void beforeSaho(Call &call)
{
    if (!opened)
        return;
    if (packs.empty())
    {
        /* The effects everyone uses (chr/cmn/1000 to 1049), then the ones its particle page has of its own. */
        addPack(false, 0, 10);
        for (Fighter fighter : {Fighter::Bakuryu, Fighter::Jenny, Fighter::Yugo, Fighter::Uranus, Fighter::Reiji})
            addPack(false, static_cast<int>(fighter), 10);
        addPack(true, 8, 0);
    }
    openPacksBefore(call, Saho);
}

static void beforeOpenPack(Call &call)
{
    if (packReturnsTo)
        call.returnsTo = packReturnsTo;
    packReturnsTo = 0;
}

/* SAHO writes "/chr/..." where the packs have "chr/...". */
static void beforeFindInPacks(Call &call)
{
    if (opened && memory.read<char>(call.arg1) == '/')
        call.arg1 += 1;
}

/* The game asks for a loose file once it is in no open pack. The disc has no loose ones but the packs. */
static void beforeSize(Call &call)
{
    if (!opened)
        return;
    const std::string name = memory.text(call.arg1);
    if (name.ends_with(".fpk") || name.ends_with(".FPK"))
        return;
    print(name);
    call.skip(0);
}

/* MODEL expects models straight from the artists and leaves this off; the disc's are black without it. */
static void beforeSetDrawing(Call &call)
{
    if (opened && memory.read<int16_t>(ViewChoice) == 1)
        call.arg1 = 0x200;
}

/* ---- SELECT: back to the main menu ---- */

static bool selectPressed = false; /* this frame */
static int closingPage = 0;        /* frames since SELECT, while a page of the debug pause is still open */
static bool leaving = false;       /* on the way back to the main menu */
static bool closing = false;       /* a pack is being closed */
static int toMenu = 0;             /* frames left to get past the title screen */

/* What the game's own QUIT in a fight sets, before the loop ends. */
static void leave()
{
    print("SELECT: back to the main menu");
    leaving = true;
    toMenu = 1200;
    memory.write<int>(SessionFlags, 0);
    memory.write<int>(SessionFlags + 0x0C, 0);
    memory.write<int>(SessionMode, 0);
    memory.write<int>(SessionFlags + 0x20, 0);
    memory.write<int>(SessionFade, 0);
    hooks.call(ResetSides, {0}); /* or the main menu thinks its choice was made already */
}

static void r3ForSelect(uint32_t address)
{
    const int pressed = memory.read<int>(address);
    memory.write<int>(address, (pressed & ~Select) | (pressed & R3 ? Select : 0));
}

/* A page of the debug pause ends by itself only (START), and with the pause open nothing loads. True once both are gone. */
static bool debugPauseClosed()
{
    const uint32_t object = memory.read<uint32_t>(DebugPause + 0xC);
    if (!memory.read<int16_t>(DebugPause + 2))
        return true;
    const uint8_t page = object ? memory.read<uint8_t>(object + 2) : 0;
    if (page == 0xF8 && ++closingPage < 120)
    {
        /* The pause copies the pad it was opened with over the one for all pads. */
        const int start = closingPage % 4 == 1 ? Start : 0;
        memory.write<int>(PadPressed, start);
        memory.write<int>(PadPressed + PadSize, start);
        memory.write<int>(AllPadsPressed, start);
        return false;
    }
    memory.write(DebugPause, std::array<int16_t, 3>{});
    return true;
}

static void afterReadPads(Call &call)
{
    const int pressed = memory.read<int>(PadPressed);
    selectPressed = false;
    if (toMenu && !leaving && call.returnsTo == 0x00101BD8) /* title screen, menus, fights */
    {
        --toMenu;
        if (global.screen == Screen::Title)
        {
            if (toMenu % 15 == 0)
            {
                memory.write<int>(PadPressed, pressed | Start);
                memory.write<int>(AllPadsPressed, memory.read<int>(AllPadsPressed) | Start);
            }
        }
        else if (global.screen != Screen::Intro && global.screen != Screen::Unknown)
            toMenu = 0;
        return;
    }
    if (!opened || leaving)
        return;
    selectPressed = (pressed & Select) != 0;
    switch (call.returnsTo)
    {
    case 0x00157520: /* viewers, debug fight, SAHO, FUMI, TAGA */
    case 0x00157800:
    case 0x00195B98:
    case 0x001A28F0:
    case 0x001BB4F0:
        r3ForSelect(PadPressed);
        r3ForSelect(PadPressed + PadRepeated);
        r3ForSelect(AllPadsPressed);
        r3ForSelect(AllPadsPressed + PadRepeated);
        break;
    case 0x00100768: /* START MENU: the main loop goes on with the SYS MODE that is set */
        if (selectPressed)
        {
            leave();
            memory.write<int>(SysMode, SysTitle);
            memory.write<int>(LoopState, -1);
            leaving = false;
            opened = 0;
        }
        break;
    case 0x0013B5C8: /* GAME MENU, VIEWER MENU and SOUND MENU do not ask PauseCheck */
    case 0x0013C690:
    case 0x00216E78:
    case 0x0021BEA0:
        if (selectPressed)
        {
            leave();
            memory.write<int>(LoopState, -1);
        }
        break;
    }
}

static void beforePauseCheck(Call &call)
{
    if (!opened || leaving || !(selectPressed || closingPage))
        return;
    switch (call.returnsTo)
    {
    case 0x00157528: /* viewers, debug fight, SAHO, FUMI, TAGA */
    case 0x00157808:
    case 0x00195BA0:
    case 0x001A28F8:
    case 0x001BB4F8:
        if (!debugPauseClosed())
            return;
        closingPage = 0;
        leave();
        selectPressed = false;
        call.skip(-1);
    }
}

static void beforeNextPart(Call &call)
{
    if (opened && leaving)
        call.skip(0);
}

/* The main loop comes here after any tool. Closes the packs the same way they were opened: ClosePack returns here
 * until none is left. After SELECT the intro itself is left out. */
static void beforeIntro(Call &call)
{
    static uint64_t back, arg;
    if (!closing)
    {
        back = call.reg(31);
        arg = call.reg(4);
    }
    if (mounted)
    {
        --mounted;
        closing = true;
        call.arg1 = memory.read<int>(PacksOpen);
        call.returnsTo = ClosePack;
        call.skip();
        return;
    }
    if (closing)
    {
        call.setReg(31, back);
        call.setReg(4, arg);
        call.arg2 = 0;
        call.arg3 = 0;
    }
    closing = false;
    if (!leaving)
        return;
    leaving = false;
    opened = 0;
    memory.write<int>(ModelKind, 0x11); /* what the game always has outside these tools */
    memory.write<int>(ModelDrawing, 1);
    call.skip();
}

void start()
{
    Menu menu = menus.main.addSubmenu("DEV FIXED");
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

    hooks.before(ViewerLoad, beforeViewerLoad);
    hooks.before(Saho, beforeSaho);
    hooks.before(OpenPack, beforeOpenPack);
    hooks.before(FindInPacks, beforeFindInPacks);
    hooks.before(DiscSize, beforeSize);
    hooks.before(HostSize, beforeSize);
    hooks.before(SetDrawing, beforeSetDrawing);

    hooks.after(ReadPads, afterReadPads);
    hooks.before(PauseCheck, beforePauseCheck);
    for (uint32_t secondHalf : {GameMenu, Viewer, DebugFight, SoundMenu2})
        hooks.before(secondHalf, beforeNextPart);
    hooks.before(EndAllTasks, [](Call &call) {
        if (opened)
            call.skip();
    });
    hooks.before(ClosePack, [](Call &call) {
        if (closing)
            call.returnsTo = Intro;
    });
    hooks.before(Intro, beforeIntro);
}
