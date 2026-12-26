/* Old fighter select: Bloody Roar 4 still has a plain fighter select, made of text only, that nothing starts. This puts
 * it in the place of the normal one. Nothing in it is fixed. Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

constexpr uint32_t Session = 0x003FEED0; /* its first number: marks. 1 = busy, 64 = go to the next phase */
constexpr uint32_t SessionMode = 0x003FEEE0, SessionFade = 0x003FFE80, FirstSide = 0x003FEF74;
constexpr uint32_t GameState = 0x003EE764, PadPressed = 0x003EE150;
constexpr uint32_t Store = 0x003EDEB8; /* the game's memory for itself */
constexpr int Cross = 0x40, Size = 0x1B0;

constexpr uint32_t UpdateSide = 0x00140B10;   /* every frame for both sides */
constexpr uint32_t StartSelect = 0x0014EFA8;  /* starts the normal fighter select */
constexpr uint32_t GetMemory = 0x00103B08, GiveBack = 0x00103A30;
constexpr uint32_t OldStart = 0x0014F4D0, OldFrame = 0x001505A0, OldDraw = 0x00150D70;
constexpr uint32_t Quit = 0x001322E8;
constexpr uint32_t LoadFight = 0x00130540; /* stage, fighter, costume, fighter, costume, when: 0 now, 2 in the background */

static int modeToStart = 0;
static bool wanted = false;    /* the next fighter select is the old one */
static bool loadNow = false;   /* the normal select loads the fighters while the player looks around, the old one does not */
static uint32_t place = 0;     /* its memory, 0 while it does not run */

static void ended(int result) /* 1 still choosing, 0 done, -1 back */
{
    if (!place || result == 1)
        return;
    print(result == 0 ? "chosen" : "back to the menu");
    hooks.call(GiveBack, {Store, place});
    place = 0;
    if (result < 0)
        hooks.call(Quit, {4}); /* 4: to the main menu */
    else
    {
        loadNow = true;
        memory.write<int>(Session, (memory.read<int>(Session) & ~1) | 64);
    }
}

void start()
{
    Menu menu = menus.main.addSubmenu("OLD SELECT");
    menu.add("ARCADE", [] { modeToStart = 2; });
    menu.add("COM BATTLE", [] { modeToStart = 8; });
    menu.add("2 PLAYERS", [] { modeToStart = 3; });

    hooks.before(UpdateSide, [](Call &call) {
        if (!modeToStart || (call.arg1 & 0xFFFFFFF) != FirstSide)
            return;
        memory.write<int>(SessionMode, modeToStart);
        memory.write<int>(GameState, 8);
        memory.write<int>(SessionFade, 0);
        memory.write<int>(Session, memory.read<int>(Session) & ~1);
        memory.write<int>(PadPressed, memory.read<int>(PadPressed) | Cross); /* as if the player had pressed it */
        modeToStart = 0;
        wanted = true;
    });

    hooks.before(StartSelect, [](Call &call) {
        if (!wanted)
            return;
        wanted = false;
        call.skip();
        hooks.call(GetMemory, {Store, Size}, [](int where) {
            if (!where)
                return print("no memory left");
            for (int i = 0; i < Size; i += 4)
                memory.write<int>(where + i, 0);
            print("the old fighter select starts");
            hooks.call(OldStart, {where, Session}, [where](int) { place = where; });
        });
    });

    hooks.before(LoadFight, [](Call &call) {
        if (loadNow)
            call.setReg(9, 0);
        loadNow = false;
    });

    events.everyFrame([] {
        if (!place)
            return;
        hooks.call(OldDraw, {place, Session});
        hooks.call(OldFrame, {place, Session}, ended);
    });
}
