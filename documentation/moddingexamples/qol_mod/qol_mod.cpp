/* Small comforts for Bloody Roar 4. Its settings in F2 > Mods have a switch for each:
 *   - skip the Hudson logo that comes after the memory card check
 *   - skip the intro video
 *   - backing out of character select goes to the main menu instead of the start screen
 *   - MAIN MENU in the pause menu of a fight, above QUIT, which still goes to the start screen. Not in career: QUIT
 *     goes to the career menu there, where the career can be saved
 * All are on at first; the choices are kept in qol.ini in this folder.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <array>
#include <fstream>

struct Switch
{
    std::string key;   /* in qol.ini */
    std::string title; /* in the settings */
    bool on = true;
};

static Switch skipLogo{"skip_logo", "Skip the Hudson logo"};
static Switch skipIntro{"skip_intro", "Skip the intro"};
static Switch backToMenu{"back_to_menu", "Backing out of character select goes to the main menu"};
static Switch menuButton{"pause_main_menu", "MAIN MENU in the pause menu"};
static Switch *const switches[] = {&skipLogo, &skipIntro, &backToMenu, &menuButton};

/* qol.ini: one line per switch, e.g. "skip_logo 1". */
static void load()
{
    std::ifstream file(global.modFolder + "qol.ini");
    std::string key;
    int on;
    while (file >> key >> on)
        for (Switch *one : switches)
            if (one->key == key)
                one->on = on != 0;
}

static void save()
{
    std::ofstream file(global.modFolder + "qol.ini");
    for (const Switch *one : switches)
        file << one->key << " " << one->on << "\n";
    if (!file)
        print("could not save qol.ini");
}

/* ---- The two videos ---- */

constexpr uint32_t PlayVideo = 0x002191A0;  /* (0: Hudson logo, 1: intro) */
constexpr uint32_t LogoReturn = 0x001003B0; /* where the game's main loop goes on after each; its other calls, such as */
constexpr uint32_t IntroReturn = 0x001003C8; /* the gallery's, are left alone */

static void beforeVideo(Call &call)
{
    if (call.returnsTo == LogoReturn && skipLogo.on)
    {
        print("skipped the Hudson logo");
        call.skip();
    }
    else if (call.returnsTo == IntroReturn && skipIntro.on)
    {
        print("skipped the intro");
        call.skip();
    }
}

/* ---- To the main menu without the start screen ---- */

constexpr uint32_t PlaySession = 0x00101D38; /* everything from character select to the end of the fight */
constexpr uint32_t SystemFlags = 0x003EFC90; /* 0x20: the player quit, so the start screen is next */
constexpr int PlayerQuit = 0x20;
constexpr int ChoosingFighters = 7; /* game.rawPhase; it is 3 in a fight, whose QUIT is left as it is */

/* The start screen's script begins with a check of FromGallery and goes straight on to the main menu when it is 1:
 * the game does that after an ending in the gallery. The menus check it too, to open the gallery again, so it must be
 * 1 for the first check only. */
constexpr uint32_t ScriptChecks = 0x001F61F0; /* (object, thread, instruction): runs the scripts' instructions 04.xx */
constexpr uint32_t FromGallery = 0x003FFE6C;
constexpr std::array<uint32_t, 4> CheckFromGallery = {0x007C1104, 0x00000F9C, 0x0000003F, 0};

static int lastPhase = 0;     /* the game sets it back to 0 when the player quits */
static bool leftFight = false; /* with MAIN MENU in the pause menu */
static bool toMenu = false;   /* the next start screen is to be passed */
static bool checking = false; /* its check is running */

static void afterSession()
{
    const bool backedOut = lastPhase == ChoosingFighters && (memory.read<int>(SystemFlags) & PlayerQuit) != 0;
    toMenu = leftFight || (backToMenu.on && backedOut);
    leftFight = false;
}

static void beforeCheck(Call &call)
{
    if (!toMenu || memory.read<std::array<uint32_t, 4>>(static_cast<uint32_t>(call.arg3)) != CheckFromGallery)
        return;
    print("back to the main menu");
    memory.write<int>(FromGallery, 1);
    toMenu = false;
    checking = true;
}

static void afterCheck()
{
    if (checking)
        memory.write<int>(FromGallery, 0);
    checking = false;
}

/* ---- MAIN MENU in the pause menu: ends the fight the way the game's own QUIT does ---- */

constexpr uint32_t Session = 0x003FEED0; /* its flags; 1: the player's choice is made */
constexpr uint32_t NextScreen = 0x003EE764;
constexpr int StartScreen = 3;
constexpr uint32_t FadeOut = 0x00125068;  /* (colour, frames) */
constexpr uint32_t SetPause = 0x00107990; /* (0: go on) */
constexpr uint32_t TellAll = 0x00104B38;  /* (1: stop), to everything that runs in a fight */
constexpr uint32_t EndPart = 0x001322E8;  /* (4: the player quit): what the session does next */
constexpr int FadeFrames = 15;

static int fading = 0; /* frames until the fight ends */
static Item button;

static After leaveFight()
{
    if (!fading)
    {
        fading = FadeFrames + 1;
        memory.write<int>(Session, memory.read<int>(Session) | 1);
        hooks.call(FadeOut, {0, FadeFrames});
    }
    return After::Stay;
}

static void everyFrame()
{
    if (const int phase = game.rawPhase)
        lastPhase = phase;
    if (!fading || --fading)
        return;
    print("left the fight for the main menu");
    leftFight = true;
    memory.write<int>(Session, memory.read<int>(Session) & ~0x20);
    memory.write<int>(NextScreen, StartScreen);
    memory.write<int>(SystemFlags, memory.read<int>(SystemFlags) | PlayerQuit);
    hooks.call(SetPause, {0});
    hooks.call(TellAll, {1});
    hooks.call(EndPart, {4});
}

static void showButton()
{
    if (menuButton.on && global.mode != Mode::Career)
        button.show();
    else
        button.hide();
}

void start()
{
    load();
    hooks.before(PlayVideo, beforeVideo);
    hooks.after(PlaySession, afterSession);
    hooks.before(ScriptChecks, beforeCheck);
    hooks.after(ScriptChecks, afterCheck);

    events.everyFrame(everyFrame);

    const Menu sure = menus.shared("qol_main_menu", "MAIN MENU");
    sure.add("YES", "Leave the fight", leaveFight);
    button = menus.pause.add("MAIN MENU", "Return to main menu");
    button.opens(sure);
    button.moveBefore(menus.pause.find("QUIT"));
    showButton();
    events.screenChange(showButton);

    events.settings([] {
        for (Switch *one : switches)
            if (ui.checkbox(one->title, one->on))
            {
                save();
                showButton();
            }
    });
}
