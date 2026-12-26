/* Locks and unlocks Bloody Roar 4's five secret fighters on the character select screen. Its settings in
 * F2 > Mods have a checkbox for each: ticked is unlocked. Until one is changed there, it is as the player's
 * own save has it. The save itself is never changed; the choices are kept in fighters.ini in this folder.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <fstream>

enum class Choice { AsSaved = -1, Locked = 0, Unlocked = 1 };

struct Secret
{
    Fighter fighter;
    std::string key; /* in fighters.ini */
    uint32_t saved;  /* where the game keeps whether the player has unlocked them (0: not yet) */
    Choice choice = Choice::AsSaved;

    void choose(Choice what)
    {
        choice = what;
        if (what == Choice::Unlocked)
            characterSelect.unlock(fighter);
        else if (what == Choice::Locked)
            characterSelect.lock(fighter);
        else
            characterSelect.resetLock(fighter);
    }
};

static Secret secrets[] = {
    {Fighter::Long, "long", 0x003FFE64},
    {Fighter::Shina, "shina", 0x003FFE60},
    {Fighter::RyohoDragon, "ryoho_dragon", 0x003FFE68},
    {Fighter::Uranus, "uranus", 0x003FFE5C},
    {Fighter::Kohryu, "kohryu", 0x003FFE58},
};

/* fighters.ini: one line per fighter that is not as in the save, e.g. "long 1". */
static void load()
{
    std::ifstream file(global.modFolder + "fighters.ini");
    std::string line, key;
    int state;
    while (std::getline(file, line))
        if (std::istringstream(line) >> key >> state)
            for (Secret &secret : secrets)
                if (secret.key == key)
                    secret.choice = state ? Choice::Unlocked : Choice::Locked;
}

static void save()
{
    std::ofstream file(global.modFolder + "fighters.ini");
    file << "# 1 unlocked, 0 locked; fighters not listed are as in your save\n";
    for (const Secret &secret : secrets)
        if (secret.choice != Choice::AsSaved)
            file << secret.key << " " << static_cast<int>(secret.choice) << "\n";
    if (!file)
        print("could not save fighters.ini");
}

void start()
{
    load();
    for (Secret &secret : secrets)
        secret.choose(secret.choice);

    events.settings([] {
        bool changed = false;
        ui.text("Ticked: unlocked. Your save is not changed.");
        for (Secret &secret : secrets)
        {
            bool open = secret.choice == Choice::AsSaved ? memory.read<int>(secret.saved) != 0 : secret.choice == Choice::Unlocked;
            if (ui.checkbox(nameOf(secret.fighter), open))
                secret.choose(open ? Choice::Unlocked : Choice::Locked), changed = true;
        }
        if (ui.button("Unlock all"))
            for (Secret &secret : secrets)
                secret.choose(Choice::Unlocked), changed = true;
        ui.sameLine();
        if (ui.button("Back to my save"))
            for (Secret &secret : secrets)
                secret.choose(Choice::AsSaved), changed = true;
        if (changed)
            save();
    });
}
