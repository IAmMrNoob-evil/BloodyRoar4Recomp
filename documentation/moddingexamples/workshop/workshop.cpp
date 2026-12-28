/* Workshop: pick a fighter, watch its animations and attacks slowly or frame by frame, change the hits and their
 * boxes, and copy the result as code for a mod of your own.
 * In the picture: left mouse button turns the camera, right one moves it, the wheel zooms.
 * WORKSHOP in the main menu opens it. F8 shows and hides the window, F9 pauses, F10 goes one frame further.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <windows.h>
#pragma comment(lib, "user32.lib") /* the keyboard and the clipboard */

/* ---- what is worked on ---- */

struct Seen /* one hit, as the game has it */
{
    int begins = 0, ends = 0; /* frames of the animation in which it can hit */
    int animation = 0, damage = 0, strength = 0;
    AttackHeight height = AttackHeight::Middle;
    HitReaction reaction = HitReaction::Normal;
    std::vector<HitBox> boxes;
};
struct Draft /* what was changed in one of the game's attacks */
{
    std::optional<int> animation;
    float speed = 1;
    std::map<int, HitChange> hits;
    bool changed() const { return animation || speed != 1 || !hits.empty(); }
};
/* A fighter of the game, or a character that a mod added. */
struct Who
{
    Fighter fighter = Fighter::Nagi; /* for a character, the one it is based on */
    int slot = 0;                    /* the character's slot, 0 for a fighter of the game */
    std::string name;
    bool operator<(const Who &other) const { return std::pair(slot, fighter) < std::pair(other.slot, other.fighter); }
};
using Key = std::pair<Who, int>; /* fighter and attack */

static std::mutex charactersLock;
static std::vector<Character> characters; /* of all mods */

static Who whoOf(const Player &player)
{
    const int slot = player.slot;
    const std::lock_guard<std::mutex> hold(charactersLock);
    for (const Character &one : characters)
        if (slot && one.slot.id == slot)
            return {one.base, slot, one.name};
    return {player.fighter, 0, nameOf(player.fighter)};
}
static AttackChange &attackOf(const Who &who, int attack) { return who.slot ? Slot(who.slot).attack(attack) : fighters.get(who.fighter).attack(attack); }

enum class Play { Nothing, Animation, GameAttack, OwnAttack };

/* The window is drawn by another thread than the game, so what both need is in here. */
struct Shared
{
    std::mutex lock;
    /* from the window to the game */
    Play play = Play::Nothing;
    bool again = false; /* start it now */
    int number = 0;
    Attack own;
    std::map<Key, Draft> apply;
    bool alone = false; /* without the opponent */
    bool ofOpponent = false; /* the animation is one of the opponent */
    bool reset = false;
    bool looks = false, reloads = true; /* look for new models; load the fight again when one is saved */
    std::string found;                  /* what looking for new ones did */
    bool repeat = true, pause = false, ownCamera = true;
    int steps = 0;
    float speed = 1, distance = 1.1f;
    float turn = 0, tip = 3, away = 4; /* the camera: around them and up in degrees, and how far away */
    Position aside;                    /* what it looks at, moved with the mouse */
    int lookAt = 0;                    /* 0 both, 1 the fighter, 2 the opponent */
    float scrub = -1; /* a moment of an animation to show, in frames */
    int shows = 0;    /* the number of that animation */
    /* from the game to the window */
    std::map<Key, std::vector<Seen>> seen;
    std::string last; /* what the last try did */
};
static Shared shared;
static std::atomic<bool> shown{false};
static std::atomic<float> covered{0}; /* how much of the picture the window hides, 0 to 1 */

/* ---- the game's side: once per frame ---- */

static bool key(int code)
{
    DWORD program = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &program);
    return program == GetCurrentProcessId() && (GetAsyncKeyState(code) & 0x8000);
}
static bool pressed(int code, bool &before)
{
    const bool now = key(code), first = now && !before;
    before = now;
    return first;
}

struct Running
{
    Play play = Play::Nothing;
    int number = 0, wait = 0, time = 0, idle = 0, hit = -1, hits = 0, damage = 0;
    bool started = false, clean = false; /* clean: nothing is changed in it, so it shows what the game has */
    std::string text;
};
static Running running;
static int hitsNow = 0, damageNow = 0;

static Position plus(Position a, Position b, float times) { return {a.x + b.x * times, a.y + b.y * times, a.z + b.z * times}; }
static Position rightOf(float turn) { return {std::cos(turn), 0, -std::sin(turn)}; }

static void look(const Shared &want)
{
    const bool alone = want.lookAt == 1 || want.alone;
    const Position a = match.players[!alone && want.lookAt == 2].position, b = match.players[!alone].position;
    const float turn = want.turn * 3.14159f / 180, tip = want.tip * 3.14159f / 180;
    Position middle = plus({(a.x + b.x) / 2, (a.y + b.y) / 2 + 0.9f, (a.z + b.z) / 2}, want.aside, 1);
    middle = plus(middle, rightOf(turn), -want.away * 0.55f * covered); /* the fighters stand in the part that is free */
    const Position back{std::sin(turn) * std::cos(tip), std::sin(tip), std::cos(turn) * std::cos(tip)};
    camera.look({plus(middle, back, want.away), middle, 47.5f});
}

/* Like in a model viewer. */
static void mouseCamera()
{
    const Mouse mouse = ui.mouse;
    if (!mouse.onPicture)
        return;
    const std::lock_guard<std::mutex> hold(shared.lock);
    if (mouse.left)
    {
        shared.turn = std::remainder(shared.turn - mouse.movedX * 0.4f, 360.0f);
        shared.tip = std::clamp(shared.tip + mouse.movedY * 0.3f, -85.0f, 85.0f);
    }
    else if (mouse.right || mouse.middle)
    {
        const float turn = shared.turn * 3.14159f / 180, tip = shared.tip * 3.14159f / 180;
        const Position up{-std::sin(turn) * std::sin(tip), std::cos(tip), -std::cos(turn) * std::sin(tip)};
        const float meters = shared.away * 0.9f / (std::max)(draw.height, 1.0f);
        shared.aside = plus(plus(shared.aside, rightOf(turn), -mouse.movedX * meters), up, mouse.movedY * meters);
    }
    if (mouse.wheel != 0)
        shared.away = std::clamp(shared.away * std::pow(0.88f, mouse.wheel), 0.5f, 15.0f);
    if (mouse.wheel != 0 || ((mouse.left || mouse.right || mouse.middle) && (mouse.movedX != 0 || mouse.movedY != 0)))
        shared.ownCamera = true;
}

/* Training starts with NEUTRAL BLOCK on: the opponent would guard while it stands. Off is the same as in the Start menu,
 * which can still change it. */
static std::atomic<bool> opened{false};
static void neutralBlockOff()
{
    const uint32_t menu = memory.read<uint32_t>(0x308830), brain = match.players[1].brain; /* the numbers of the pause menu */
    if (menu)
        memory.write<uint32_t>(menu + 4 * 25, 0);
    if (brain)
        memory.write<uint32_t>(brain + 4, memory.read<uint32_t>(brain + 4) | 1);
}

/* Takes the opponent away: nothing can hit, grab or see it. */
static void takeAway(bool wanted)
{
    static bool gone = false;
    if (!wanted && !gone)
        return;
    Player &player = match.players[0], &other = match.players[1];
    if (wanted)
    {
        static int count = 0;
        if (!gone || count++ % 20 == 0)
            other.effects.vanish(1);
        for (const BodyBox &box : other.hurtBoxes)
            box.on = false;
        const float side = other.position.x < player.position.x ? -1.0f : 1.0f;
        other.position = {player.position.x + side * 6, 0, player.position.z};
    }
    else if (match.running)
    {
        other.effects.appear(1);
        for (const BodyBox &box : other.hurtBoxes)
            box.on = true;
        other.position = {player.position.x + 1.5f, 0, player.position.z};
    }
    gone = wanted;
}

/* Writes down what the hit that just began is like. */
static void remember(Player &player, std::vector<Seen> &all, int hit)
{
    const float now = player.animation.time * 60 - 1; /* counted like in the frame data */
    Seen one;
    one.begins = static_cast<int>(std::lround(now)) + player.attack.framesUntilHit;
    one.ends = static_cast<int>(std::lround(now)) + player.attack.framesHitting;
    one.animation = player.animation.number;
    one.damage = player.attack.damage, one.strength = player.attack.strength;
    one.height = player.attack.height, one.reaction = player.attack.reaction;
    one.boxes = player.attack.boxes;
    if (static_cast<int>(all.size()) <= hit)
        all.resize(hit + 1);
    all[hit] = one;
}

static void begin(Player &player, const Shared &want)
{
    hitsNow = damageNow = 0;
    running.time = running.idle = 0, running.hit = -1, running.started = false;
    if (running.play == Play::Animation)
        player.animation.play(running.number);
    else if (running.play == Play::OwnAttack)
        player.startAttack(want.own);
    else
        player.startAttack(running.number);
}

static MatchSetup loaded; /* the fight that the workshop opened */
static bool ours = false, resume = false, loading = false;

static void readCharacters()
{
    std::vector<Character> all = characterSelect.characters;
    const std::lock_guard<std::mutex> swap(charactersLock);
    characters = std::move(all);
}

/* Loads the fight again when a file of one of its characters was saved. Blender writes several, so it waits until nothing
 * has changed for a second. */
static std::map<int, uint64_t> loadedWith; /* by slot */
static void watchFiles()
{
    static int count = 0, calm = 0;
    static uint64_t before = 0;
    static int waits = 0;
    if ((waits = loading ? waits + 1 : 0) > 1800) /* it never came */
        loading = false;
    if (!ours || loading || !match.fighting || match.paused || ++count % 20)
        return;
    uint64_t now = 0;
    bool changed = false;
    for (int i = 0; i < 2; ++i)
        if (const int slot = loaded.slots[i])
        {
            const uint64_t saved = Slot(slot).saved;
            now = now * 31 + saved;
            if (!shared.reloads || !loadedWith.count(slot))
                loadedWith[slot] = saved;
            changed = changed || loadedWith[slot] != saved;
        }
    calm = changed && now == before ? calm + 1 : 0;
    before = now;
    if (calm < 3)
        return;
    calm = 0;
    characterSelect.lookForNew();
    for (const int slot : loaded.slots)
        if (slot)
            loadedWith[slot] = Slot(slot).saved;
    if (match.loadFight(loaded))
        loading = true, resume = running.play != Play::Nothing, shared.found = "Loaded again: a file was saved";
}

static void everyFrame()
{
    static bool f8 = false, f9 = false, f10 = false;
    if (pressed(VK_F8, f8))
        shown = !shown;
    const bool pauses = pressed(VK_F9, f9), steps = pressed(VK_F10, f10);

    const std::lock_guard<std::mutex> hold(shared.lock);
    if (shown && pauses)
        shared.pause = !shared.pause;
    if (shown && steps)
        shared.pause = true, ++shared.steps;
    static int count = 0;
    if (std::exchange(shared.looks, false))
    {
        const int found = global.screen == Screen::CharacterSelect ? -1 : characterSelect.lookForNew();
        shared.found = found < 0 ? "Not on character select" : found == 0 ? "Nothing new" : "New: " + std::to_string(found) + (found == 1 ? " character" : " characters");
        count = 0;
    }
    if (count++ % 120 == 0)
        readCharacters();
    if (shown)
        watchFiles();
    static bool wasSlow = false, looked = false;
    if (!shown || !match.fighting || match.paused || loading)
    {
        if (std::exchange(looked, false))
            camera.release();
        if (std::exchange(wasSlow, false))
            match.speed.stopSlowMotion();
        running = {};
        takeAway(false);
        return;
    }
    if (std::exchange(shared.reset, false))
    {
        shared.pause = false;
        if (global.mode == Mode::Training)
            controllers.players[0].press(Button::Select);
        if (running.play != Play::Nothing)
            running.wait = 180, running.time = 0;
    }
    if (std::exchange(resume, false))
        shared.again = true;
    if (opened.exchange(false))
        neutralBlockOff();
    takeAway(shared.alone);
    Player &player = match.players[0], &other = match.players[1];
    Player &actor = shared.ofOpponent ? other : player; /* who does the animation */

    for (const auto &[where, draft] : shared.apply)
    {
        AttackChange &change = attackOf(where.first, where.second);
        change.animation = draft.animation, change.speed = draft.speed, change.hits.all = draft.hits;
    }
    shared.apply.clear();

    if (shared.ownCamera)
        look(shared), looked = true;
    else if (std::exchange(looked, false))
        camera.release();

    /* time: a frame passes, or it does not */
    static float posed = -1; /* the moment that the model shows */
    if (shared.pause && shared.steps == 0)
    {
        if (shared.scrub >= 0)
        {
            static int tries = 0, settle = 0;
            if (actor.animation.number != shared.shows)
                posed = -1;
            if (actor.animation.number != shared.shows && tries < 60) /* another one is on: this one first */
            {
                if (tries++ % 10 == 0)
                    actor.animation.play(shared.shows, 0.001f);
                running = {}, settle = 2;
                return;
            }
            if (settle > 0 && settle--)
                return;
            tries = 0;
            if (shared.scrub != posed) /* the game only makes a new pose when a frame passes: one, up to this moment */
            {
                posed = shared.scrub;
                actor.animation.time = (std::max)(posed - 1, 0.0f) / 60;
                return;
            }
            actor.animation.time = posed / 60;
        }
        match.speed.freeze(1);
        if (!shared.again)
            return;
    }
    if (shared.steps > 0)
        --shared.steps;
    if (!shared.pause && shared.speed < 0.99f)
    {
        static float sum = 0;
        wasSlow = true;
        if ((sum += shared.speed) < 1)
        {
            match.speed.freeze(1);
            return;
        }
        sum -= 1;
    }
    else
        wasSlow = false;
    shared.scrub = posed = -1;

    if (std::exchange(shared.again, false))
    {
        running = {};
        running.play = shared.play, running.number = shared.number, running.wait = 180;
        if (running.play == Play::GameAttack)
        {
            const AttackChange &change = attackOf(whoOf(player), running.number); /* makes it known to the framework */
            running.clean = !change.animation && change.speed == 1 && change.hits.all.empty();
        }
    }
    if (running.play == Play::Nothing)
        return;

    if (running.wait > 0) /* until both stand still */
    {
        const bool ready = player.action <= 3 && other.action <= 3;
        --running.wait;
        if (ready && running.wait > 12)
            running.wait = 12;
        if (running.wait == 10)
        {
            player.position = {-shared.distance / 2, 0, 0};
            if (!shared.alone)
                other.position = {shared.distance / 2, 0, 0};
            player.health = player.maxHealth, other.health = other.maxHealth;
        }
        if (running.wait == 0)
            begin(running.play == Play::Animation ? actor : player, shared);
        return;
    }

    ++running.time;
    const bool on = running.play == Play::Animation ? actor.animation.number == running.number : player.action >= 144;
    running.started = running.started || on;
    if (running.play == Play::GameAttack && on && player.action % 0x1000 == running.number + 144 && player.attack.hit != running.hit)
    {
        running.hit = player.attack.hit;
        if (running.clean && running.hit >= 0)
            remember(player, shared.seen[{whoOf(player), running.number}], running.hit);
    }
    const bool ended = running.play == Play::Animation && actor.animation.time >= actor.animation.length - 0.02f;
    running.idle = on && !ended ? 0 : running.idle + 1;
    if (running.idle == 20 || running.time > 600)
    {
        if (running.play != Play::Animation)
            shared.last = !running.started ? "It did not start"
                                           : std::to_string(hitsNow) + (hitsNow == 1 ? " hit, " : " hits, ") + std::to_string(damageNow) + " damage";
        if (running.play == Play::GameAttack && running.started)
            shared.seen[{whoOf(player), running.number}]; /* seen, even if it has no hits */
        if (shared.repeat && running.time <= 600 && running.started)
            running.wait = 180, running.time = 0;
        else
            running.play = Play::Nothing;
    }
}

/* ---- the code to copy ---- */

static std::string codeOf(Fighter fighter)
{
    static const std::map<Fighter, const char *> special = {{Fighter::RyohoMana, "RyohoMana"}, {Fighter::RyohoDragon, "RyohoDragon"}};
    const auto found = special.find(fighter);
    return std::string("Fighter::") + (found == special.end() ? nameOf(fighter) : found->second);
}
/* What moves are added to: the fighter, or the slot of a character. */
static std::string ownerCode(const Who &who)
{
    if (!who.slot)
        return "fighters.get(" + codeOf(who.fighter) + ")";
    std::string name;
    for (const char letter : who.name)
        name += letter == '"' || letter == '\\' ? std::string("\\") + letter : std::string(1, letter);
    return "characterSelect.find(\"" + name + "\")";
}
static std::string isCode(const Who &who) { return who.slot ? "player.slot == " + ownerCode(who) + ".id" : "player.fighter == " + codeOf(who.fighter); }
static std::string copied(const Who &who, bool done)
{
    if (!done)
        return "The clipboard did not take it.";
    return who.slot ? "Copied. Put it into start() of the mod that " + who.name + " is in." : "Copied. Put it into start() of your mod.";
}
static const char *const heights[] = {"High", "Middle", "Low"};
static const char *const reactions[] = {"Normal", "Stagger", "Launch", "KnockAway", "Slam"};
static std::string number(float value)
{
    std::ostringstream text;
    text << std::round(value * 1000) / 1000;
    std::string done = text.str();
    return done + (done.find('.') == std::string::npos ? "" : "f");
}
static bool moved(Position by) { return by.x != 0 || by.y != 0 || by.z != 0; }
static std::string placeCode(Position by) { return "{" + number(by.x) + ", " + number(by.y) + ", " + number(by.z) + "}"; }
static std::string boxCode(const std::vector<HitBox> &boxes, const std::string &hit)
{
    std::string text;
    for (const HitBox &box : boxes)
        text += "    " + hit + ".addHitBox(" + std::to_string(box.bone) + ", " + number(box.size) + (moved(box.offset) ? ", " + placeCode(box.offset) : "") + ");\n";
    return text;
}

static std::string codeOf(const Key &where, const Draft &draft)
{
    const std::string name = "attack" + std::to_string(where.second);
    std::string text = "    AttackChange &" + name + " = " + ownerCode(where.first) + ".attack(" + std::to_string(where.second) + ");\n";
    if (draft.animation)
        text += "    " + name + ".animation = " + std::to_string(*draft.animation) + ";\n";
    if (draft.speed != 1)
        text += "    " + name + ".speed = " + number(draft.speed) + ";\n";
    for (const auto &[index, hit] : draft.hits)
    {
        const std::string start = name + ".hits[" + std::to_string(index) + "]";
        const auto line = [&](const char *what, const std::string &value) { text += "    " + start + "." + what + " = " + value + ";\n"; };
        if (hit.damage) line("damage", std::to_string(*hit.damage));
        if (hit.strength) line("strength", std::to_string(*hit.strength));
        if (hit.later) line("later", std::to_string(hit.later));
        if (hit.active) line("active", std::to_string(*hit.active));
        if (hit.hitStun) line("hitStun", std::to_string(*hit.hitStun));
        if (hit.guardStun) line("guardStun", std::to_string(*hit.guardStun));
        if (hit.opponentAnimation) line("opponentAnimation", std::to_string(*hit.opponentAnimation));
        if (hit.height) line("height", std::string("AttackHeight::") + heights[static_cast<int>(*hit.height)]);
        if (hit.reaction) line("reaction", std::string("HitReaction::") + reactions[static_cast<int>(*hit.reaction)]);
        if (hit.boxSize != 1) line("boxSize", number(hit.boxSize));
        if (moved(hit.boxOffset)) line("boxOffset", placeCode(hit.boxOffset));
        text += boxCode(hit.boxes, start);
    }
    return text;
}

static std::string codeOf(const Who &who, const Attack &attack, const std::string &command)
{
    std::string text = "    Attack move;\n    move.animation = " + std::to_string(attack.animation) + ";\n";
    if (!attack.hits.empty())
        text += "    move.recovery = " + std::to_string(attack.recovery) + ";\n";
    for (size_t i = 0; i < attack.hits.size(); ++i)
    {
        const Hit &hit = attack.hits[i];
        const std::string name = "hit" + std::to_string(i + 1);
        const auto line = [&](const char *what, const std::string &value) { text += "    " + name + "." + what + " = " + value + ";\n"; };
        text += "\n    Hit &" + name + " = move.addHit();\n";
        line("windup", std::to_string(hit.windup)), line("active", std::to_string(hit.active));
        line("damage", std::to_string(hit.damage)), line("strength", std::to_string(hit.strength));
        if (hit.hitStun >= 0) line("hitStun", std::to_string(hit.hitStun));
        if (hit.guardStun >= 0) line("guardStun", std::to_string(hit.guardStun));
        if (hit.opponentAnimation >= 0) line("opponentAnimation", std::to_string(hit.opponentAnimation));
        if (hit.height != AttackHeight::Middle) line("height", std::string("AttackHeight::") + heights[static_cast<int>(hit.height)]);
        if (hit.reaction != HitReaction::Normal) line("reaction", std::string("HitReaction::") + reactions[static_cast<int>(hit.reaction)]);
        text += boxCode(hit.boxes, name);
    }
    return text + "\n    " + ownerCode(who) + ".addSpecialMove(\"" + command + "\", [move](Player &player) { player.startAttack(move); });\n";
}

static bool copy(const std::string &text)
{
    if (!OpenClipboard(nullptr))
        return false;
    EmptyClipboard();
    bool done = false;
    if (const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1))
    {
        if (void *const at = GlobalLock(memory))
        {
            std::memcpy(at, text.c_str(), text.size() + 1);
            GlobalUnlock(memory);
            done = SetClipboardData(CF_TEXT, memory) != nullptr;
        }
        if (!done)
            GlobalFree(memory);
    }
    CloseClipboard();
    return done;
}

/* ---- the window ---- */

static const Fighter everyone[] = {Fighter::Alice, Fighter::Bakuryu, Fighter::Busuzima, Fighter::Gado, Fighter::Jenny, Fighter::Kohryu, Fighter::Long,
                                   Fighter::Shina, Fighter::Shenlong, Fighter::Stun, Fighter::Uriko, Fighter::Uranus, Fighter::Xion, Fighter::Yugo,
                                   Fighter::Nagi, Fighter::Reiji, Fighter::RyohoMana, Fighter::RyohoDragon};
static std::map<Key, Draft> drafts;
static int pickFighter = 14, pickOther = 12, pickStage = 1, pickCostume = 0;
static int animation = 0, attack = 0, scrub = 0;
static Attack ownAttack;
static std::string command = "22P", note;
static bool showBoxes = true, showCollision = true;
static int page = 0; /* of the window */
static int whose = 0, answer = 0; /* 0 the fighter, 1 the opponent; its last animation */

/* The game's fighters, then the characters of the mods. */
static std::vector<Who> choices()
{
    std::vector<Who> all;
    for (const Fighter fighter : everyone)
        all.push_back({fighter, 0, nameOf(fighter)});
    const std::lock_guard<std::mutex> hold(charactersLock);
    for (const Character &one : characters)
        all.push_back({one.base, one.slot.id, one.name});
    return all;
}

static std::vector<Slot::Choice> costumesOf(const Who &who) { return (who.slot ? Slot(who.slot) : characterSelect.find(who.fighter)).costumes; }

static std::atomic<bool> opens{false};
static void open()
{
    MatchSetup setup;
    setup.mode = Mode::Training;
    const std::vector<Who> all = choices();
    const Who &one = all[pickFighter % all.size()], &other = all[pickOther % all.size()];
    setup.fighters[0] = one.fighter, setup.fighters[1] = other.fighter;
    setup.slots[0] = one.slot, setup.slots[1] = other.slot;
    if (const auto costumes = costumesOf(one); pickCostume < static_cast<int>(costumes.size()))
        setup.costumes[0] = costumes[pickCostume].number;
    setup.stage = pickStage;
    if (match.loadFight(setup))
    {
        const std::lock_guard<std::mutex> hold(shared.lock);
        loaded = setup, shown = true, opens = true, resume = false;
    }
}

/* < name >: gives true when it was changed. */
static bool choose(const std::string &label, int &value, int count, const std::string &name)
{
    const int before = value;
    if (ui.button("<##" + label))
        value = (value + count - 1) % count;
    ui.sameLine();
    if (ui.button(">##" + label))
        value = (value + 1) % count;
    ui.sameLine();
    ui.text(label.substr(0, label.find("##")) + ": " + name);
    return value != before;
}
/* A number the game has, until it is moved. */
static bool edit(const std::string &label, std::optional<int> &value, int usual, int least, int most)
{
    int now = value.value_or(usual);
    if (!ui.slider(label, now, least, most))
        return false;
    value = now;
    return true;
}
template <class Kind>
static bool chooseKind(const std::string &label, Kind &value, const char *const *names, int count)
{
    int now = static_cast<int>(value);
    if (!choose(label, now, count, names[now]))
        return false;
    value = static_cast<Kind>(now);
    return true;
}
static bool move(const std::string &end, Position &by)
{
    bool changed = ui.slider("Move x" + end, by.x, -1.0f, 1.0f);
    changed |= ui.slider("Move y" + end, by.y, -1.0f, 1.0f);
    return ui.slider("Move z" + end, by.z, -1.0f, 1.0f) || changed;
}
static std::string partName(int bone)
{
    static const std::map<int, const char *> names = {{3, "hip"}, {4, "waist"}, {5, "chest"}, {6, "head"}, {7, "right shoulder"}, {8, "right upper arm"}, {9, "right lower arm"},
        {10, "right hand"}, {11, "left shoulder"}, {12, "left upper arm"}, {13, "left lower arm"}, {14, "left hand"}, {15, "right upper leg"}, {16, "right lower leg"},
        {17, "right foot"}, {18, "left upper leg"}, {19, "left lower leg"}, {20, "left foot"}, {21, "neck"}};
    const auto found = names.find(bone);
    return found == names.end() ? "body part " + std::to_string(bone) : found->second;
}
static bool editBoxes(const std::string &end, std::vector<HitBox> &boxes, int &which)
{
    bool changed = false;
    if (const int count = static_cast<int>(boxes.size()); count > 0)
    {
        which = std::clamp(which, 0, count - 1);
        choose("Hit box##" + end, which, count, std::to_string(which + 1) + " of " + std::to_string(count));
        HitBox &box = boxes[which];
        const std::string tail = "##" + end + "." + std::to_string(which);
        changed |= ui.slider(partName(box.bone) + tail, box.bone, 3, 21);
        changed |= ui.slider("Size in meters" + tail, box.size, 0.02f, 1.5f);
        changed |= move(tail, box.offset);
        if (ui.button("Remove this box" + tail))
            boxes.erase(boxes.begin() + which), changed = true;
        ui.sameLine();
    }
    if (boxes.size() < 10 && ui.button("Add a hit box##" + end))
        which = static_cast<int>(boxes.size()), boxes.push_back({10, 0.15f}), changed = true;
    return changed;
}

static void start(Play what, int number)
{
    const std::lock_guard<std::mutex> hold(shared.lock);
    shared.play = what, shared.number = number, shared.ofOpponent = what == Play::Animation && whose == 1, shared.own = ownAttack, shared.again = true, shared.pause = false;
}

/* "attack 128, animation 416, frame 14 of 55" */
static std::string doesNow(const Player &player)
{
    const int length = static_cast<int>(std::lround(player.animation.length * 60));
    int frame = static_cast<int>(std::lround(player.animation.time * 60));
    if (length > 0 && frame > length)
        frame %= length; /* it repeats */
    const int attack = player.action % 0x1000 - 144;
    return (attack >= 0 ? "attack " + std::to_string(attack) + ", " : "") + "animation " + std::to_string(player.animation.number) + ", frame " + std::to_string(frame) + " of " + std::to_string(length);
}

static void timePart()
{
    const std::lock_guard<std::mutex> hold(shared.lock);
    ui.checkbox("Pause (F9)", shared.pause);
    ui.sameLine();
    if (ui.button("One frame (F10)"))
        shared.pause = true, ++shared.steps;
    ui.sameLine();
    if (ui.button("Reset"))
        shared.reset = true;
    ui.slider("Speed", shared.speed, 0.05f, 1.0f);
    ui.text("Fighter:  " + doesNow(match.players[0]));
    ui.text("Opponent: " + doesNow(match.players[1]));
}

static void fightPart(bool ready)
{
    const std::vector<Who> all = choices();
    const int count = static_cast<int>(all.size());
    const auto pick = [&](const std::string &label, int &value) {
        value = value < count ? value : 0;
        const Who &who = all[value];
        choose(label, value, count, who.name + (who.slot ? " (from " + std::string(nameOf(who.fighter)) + ")" : ""));
    };
    const int before = pickFighter;
    pick("Fighter", pickFighter);
    if (pickFighter != before)
        pickCostume = 0;
    std::vector<std::string> costumes;
    for (const Slot::Choice &one : costumesOf(all[pickFighter]))
        costumes.push_back(one.name.empty() ? "Costume " + std::to_string(costumes.size() + 1) : one.name);
    if (!costumes.empty())
    {
        pickCostume = std::clamp(pickCostume, 0, static_cast<int>(costumes.size()) - 1);
        ui.dropdown("Costume", pickCostume, costumes);
    }
    pick("Opponent", pickOther);
    ui.slider("Stage", pickStage, 1, 11);
    if (ui.button("Load them"))
        open();
    ui.sameLine();
    const bool looks = ui.button("Look for new models");
    {
        const std::lock_guard<std::mutex> hold(shared.lock);
        shared.looks = shared.looks || looks;
        ui.checkbox("Load again when a model is saved", shared.reloads);
        if (!shared.found.empty())
            ui.text(shared.found);
    }
    if (!ready)
        return;
    const std::lock_guard<std::mutex> hold(shared.lock);
    ui.text(" ");
    ui.checkbox("Again and again", shared.repeat);
    ui.checkbox("Without the opponent", shared.alone);
    if (ui.checkbox("Show hit and hurt boxes", showBoxes))
        match.showBoxes = showBoxes;
    if (ui.checkbox("Show collision boxes (yellow)", showCollision))
        match.showCollision = showCollision;
    ui.slider("Distance", shared.distance, 0.5f, 6.0f);
    ui.text(" ");
    ui.checkbox("Camera of the workshop", shared.ownCamera);
    ui.text("Left mouse button: turn");
    ui.text("Right mouse button: move");
    ui.text("Wheel: zoom");
    const char *const lookAt[] = {"both", "the fighter", "the opponent"};
    if (choose("Look at", shared.lookAt, 3, lookAt[shared.lookAt]))
        shared.aside = {};
    ui.slider("Around", shared.turn, -180.0f, 180.0f);
    ui.slider("Up and down", shared.tip, -85.0f, 85.0f);
    ui.slider("Away", shared.away, 0.5f, 15.0f);
    if (ui.button("Camera back to the start"))
        shared.turn = 0, shared.tip = 3, shared.away = 4, shared.aside = {}, shared.lookAt = 0;
}

/* What the opponent does when the hit lands; -1: as the game has it. */
static bool editAnswer(const std::string &end, int &number)
{
    bool own = number >= 0, changed = false;
    if (ui.checkbox("Own animation of the opponent" + end, own))
        number = own ? (std::max)(answer, 0) : -1, changed = true;
    if (own && ui.slider("Its number" + end, number, 0, 999))
        changed = true;
    if (own && !match.players[1].animation.has(number))
        ui.text("The opponent has none with this number");
    return changed;
}

static void animationPart()
{
    if (ui.dropdown("Who##animation", whose, {"the fighter", "the opponent"}))
    {
        const std::lock_guard<std::mutex> hold(shared.lock);
        shared.scrub = -1;
    }
    Player &player = match.players[whose];
    if (whose == 1)
        answer = animation; /* the number to start with in a hit */
    const auto step = [&](int by) {
        for (int next = animation + by; next >= 0 && next < 1000; next += by)
            if (player.animation.has(next))
            {
                animation = next;
                start(Play::Animation, animation);
                return;
            }
    };
    if (ui.button("<##animation"))
        step(-1);
    ui.sameLine();
    if (ui.button(">##animation"))
        step(1);
    ui.sameLine();
    ui.slider("Number##animation", animation, 0, 999);
    if (!player.animation.has(animation))
        ui.text("There is none with this number");
    else if (ui.button("Play##animation"))
        start(Play::Animation, animation);

    const int length = static_cast<int>(std::lround(player.animation.lengthOf(animation) * 60));
    const std::lock_guard<std::mutex> hold(shared.lock);
    const bool still = shared.pause && shared.scrub >= 0 && shared.shows == animation;
    scrub = still ? static_cast<int>(shared.scrub) : player.animation.number == animation ? static_cast<int>(std::lround(player.animation.time * 60)) : 0;
    if (length > 0 && scrub > length)
        scrub %= length; /* it repeats */
    if (length > 0 && ui.slider("Frame of " + std::to_string(length) + "##frame", scrub, 0, length))
        shared.pause = true, shared.ofOpponent = whose == 1, shared.shows = animation, shared.scrub = static_cast<float>(scrub);
}

static void attackPart(Player &player)
{
    const Who who = whoOf(player);
    const std::vector<int> all = player.attacks;
    const auto step = [&](int by) {
        for (int next = attack + by; next >= 0 && next < 576; next += by)
            if (std::find(all.begin(), all.end(), next) != all.end())
            {
                attack = next;
                start(Play::GameAttack, attack);
                return;
            }
    };
    int row = 0;
    std::vector<std::string> before;
    for (const SpecialMove &move : player.specialMoves)
    {
        if (move.input.size() < 3 || std::find(before.begin(), before.end(), move.input) != before.end())
            continue; /* plain buttons and throws; the numbers below have them */
        before.push_back(move.input);
        if (row++ % 6)
            ui.sameLine();
        if (ui.button(move.input + "##" + std::to_string(row)))
            attack = move.attack, start(Play::GameAttack, attack);
    }
    if (ui.button("<##attack"))
        step(-1);
    ui.sameLine();
    if (ui.button(">##attack"))
        step(1);
    ui.sameLine();
    ui.slider("Number##attack", attack, 0, 575);
    if (std::find(all.begin(), all.end(), attack) == all.end())
    {
        ui.text("There is none with this number");
        return;
    }
    if (ui.button("Play##attack"))
        start(Play::GameAttack, attack);

    const Key where{who, attack};
    std::optional<std::vector<Seen>> seen;
    {
        const std::lock_guard<std::mutex> hold(shared.lock);
        ui.sameLine();
        ui.text(shared.last);
        if (const auto found = shared.seen.find(where); found != shared.seen.end())
            seen = found->second;
    }
    if (!seen)
    {
        ui.text("Play it once, then its hits show up here.");
        return;
    }
    Draft &draft = drafts[where];
    bool changed = false;
    changed |= ui.slider("Speed of the attack", draft.speed, 0.25f, 3.0f);
    bool other = draft.animation.has_value();
    if (ui.checkbox("Another animation", other))
        draft.animation = other ? std::optional<int>(animation) : std::nullopt, changed = true;
    if (draft.animation)
        changed |= ui.slider("Its number", *draft.animation, 0, 999);
    if (seen->empty())
        ui.text("It has no hits.");
    if (const int count = static_cast<int>(seen->size()); count > 0)
    {
        static int i = 0, box = 0;
        i = (std::min)(i, count - 1);
        choose("Hit", i, count, std::to_string(i + 1) + " of " + std::to_string(count));
        const Seen &usual = (*seen)[i];
        const std::string end = "##" + std::to_string(i);
        HitChange hit = draft.hits.count(i) ? draft.hits[i] : HitChange{};
        bool touched = false;
        ui.text("hits[" + std::to_string(i) + "], frames " + std::to_string(usual.begins) + " to " + std::to_string(usual.ends) + (draft.hits.count(i) ? "  (changed)" : ""));
        touched |= edit("Damage" + end, hit.damage, usual.damage, 0, 100);
        touched |= edit("Strength" + end, hit.strength, usual.strength, 0, 60);
        touched |= ui.slider("Later" + end, hit.later, -30, 60);
        touched |= edit("Active" + end, hit.active, usual.ends - usual.begins, 1, 60);
        AttackHeight height = hit.height.value_or(usual.height);
        if (chooseKind("Height" + end, height, heights, 3))
            hit.height = height, touched = true;
        HitReaction reaction = hit.reaction.value_or(usual.reaction);
        if (chooseKind("Reaction" + end, reaction, reactions, 5))
            hit.reaction = reaction, touched = true;
        int number = hit.opponentAnimation.value_or(-1);
        if (editAnswer(end, number))
            hit.opponentAnimation = number < 0 ? std::nullopt : std::optional<int>(number), touched = true;
        bool own = !hit.boxes.empty();
        if (ui.checkbox("Own hit boxes" + end, own))
            hit.boxes = own ? usual.boxes : std::vector<HitBox>{}, touched = true;
        if (hit.boxes.empty())
            touched |= ui.slider("Size of the boxes" + end, hit.boxSize, 0.1f, 5.0f), touched |= move("##all" + end, hit.boxOffset);
        else
            touched |= editBoxes("hit" + std::to_string(i), hit.boxes, box);
        if (touched)
            draft.hits[i] = hit, changed = true;
        if (draft.hits.count(i) && ui.button("Like the game has it" + end))
            draft.hits.erase(i), changed = true;
    }
    ui.text(" ");
    if (draft.changed() && ui.button("Everything like the game has it"))
        draft = {}, changed = true;
    if (draft.changed() && ui.button("Copy as code"))
        note = copied(who, copy(codeOf(where, draft)));
    if (!seen->empty() && ui.button("Make an attack of my own out of it"))
    {
        ownAttack = {};
        ownAttack.animation = draft.animation.value_or(seen->front().animation);
        int before = 0;
        for (const Seen &usual : *seen)
        {
            Hit &hit = ownAttack.addHit();
            hit.windup = (std::max)(usual.begins - before, 1), hit.active = (std::max)(usual.ends - usual.begins, 1);
            hit.damage = usual.damage, hit.strength = usual.strength, hit.height = usual.height, hit.reaction = usual.reaction, hit.boxes = usual.boxes;
            before = usual.ends;
        }
        page = 3;
    }
    if (!note.empty())
        ui.text(note);
    if (changed)
    {
        const std::lock_guard<std::mutex> hold(shared.lock);
        shared.apply[where] = draft;
    }
}

/* What the body boxes of a form were like before anything was changed. */
struct Usual
{
    float size;
    Position offset;
    bool on;
};
static std::map<std::pair<Who, bool>, std::vector<Usual>> usuals;
static std::atomic<bool> forget{false}; /* another fight: the game has set its boxes up again */

static bool editBody(const std::string &end, const BodyBox &box, const Usual &usual)
{
    float size = box.size;
    Position offset = box.offset;
    if (ui.slider("Size in meters" + end, size, 0.02f, 1.5f))
        box.size = size;
    if (move(end, offset))
        box.offset = offset;
    const auto other = [](float a, float b) { return std::fabs(a - b) > 0.0005f; };
    const bool changed = other(box.size, usual.size) || other(offset.x, usual.offset.x) || other(offset.y, usual.offset.y) || other(offset.z, usual.offset.z) || box.on != usual.on;
    if (changed && ui.button("Like the game has it" + end))
        box.size = usual.size, box.offset = usual.offset, box.on = usual.on;
    return changed;
}
static std::string bodyCode(const std::string &name, const BodyBox &box, const Usual &usual)
{
    std::string text;
    const Position now = box.offset;
    if (std::fabs(box.size - usual.size) > 0.0005f)
        text += "            " + name + ".size = " + number(box.size) + ";\n";
    if (moved({number(now.x) == number(usual.offset.x) ? 0.0f : 1.0f, number(now.y) == number(usual.offset.y) ? 0.0f : 1.0f, number(now.z) == number(usual.offset.z) ? 0.0f : 1.0f}))
        text += "            " + name + ".offset = " + placeCode(now) + ";\n";
    if (box.on != usual.on)
        text += "            " + name + ".on = " + (box.on ? "true" : "false") + ";\n";
    return text;
}

/* One list of boxes: pick one, change it, or all at once. usual: what they were like. */
static void editBodies(const std::string &title, const std::vector<BodyBox> &boxes, const Usual *usual, int &which, bool canBeOff)
{
    const int count = static_cast<int>(boxes.size());
    which = std::clamp(which, 0, count - 1);
    const std::string end = "##" + title + std::to_string(which);
    choose(title, which, count, std::to_string(which + 1) + " of " + std::to_string(count) + ", " + partName(boxes[which].bone));
    if (bool on = boxes[which].on; canBeOff && ui.checkbox("On" + end, on))
        boxes[which].on = on;
    editBody(end, boxes[which], usual[which]);
    float all = usual[0].size > 0 ? boxes[0].size / usual[0].size : 1;
    if (ui.slider("All of them, times##" + title, all, 0.1f, 4.0f))
        for (int i = 0; i < count; ++i)
            boxes[i].size = usual[i].size * all;
}

static void bodyPart(Player &player)
{
    if (forget.exchange(false))
        usuals.clear();
    const std::vector<BodyBox> hurt = player.hurtBoxes, collision = player.collisionBoxes;
    if (hurt.empty() || collision.empty())
        return ui.text("There are no boxes to change now.");
    std::vector<Usual> &usual = usuals[{whoOf(player), player.isBeast}];
    if (usual.size() != hurt.size() + collision.size())
    {
        usual.clear();
        for (const auto *list : {&hurt, &collision})
            for (const BodyBox &box : *list)
                usual.push_back({box.size, box.offset, box.on});
    }
    static int whichHurt = 0, whichCollision = 0;
    const Usual *const usualCollision = usual.data() + hurt.size();
    ui.text("Where it can be hit");
    editBodies("Hurt box", hurt, usual.data(), whichHurt, true);
    ui.text(" ");
    ui.text("What the other fighter bumps into");
    editBodies("Collision box", collision, usualCollision, whichCollision, false);
    ui.text(" ");
    if (ui.button("Copy as code##body"))
    {
        std::string text;
        for (size_t i = 0; i < hurt.size(); ++i)
            text += bodyCode("player.hurtBoxes[" + std::to_string(i) + "]", hurt[i], usual[i]);
        for (size_t i = 0; i < collision.size(); ++i)
            text += bodyCode("player.collisionBoxes[" + std::to_string(i) + "]", collision[i], usualCollision[i]);
        const Who owner = whoOf(player);
        const std::string who = isCode(owner);
        if (text.empty())
            note = "Nothing is changed yet.";
        else
        {
            text = player.isBeast ? "    events.beastChange([](Player &player) {\n        if (" + who + " && player.isBeast)\n        {\n" + text + "        }\n    });\n"
                                  : "    events.roundStart([] {\n        for (Player &player : match.players)\n        if (" + who + " && !player.isBeast)\n        {\n" + text + "        }\n    });\n";
            note = copied(owner, copy(text));
        }
    }
    if (!note.empty())
        ui.text(note);
}

static void ownPart(Player &player)
{
    if (ownAttack.animation < 0)
        ownAttack.animation = 150;
    ui.slider("Animation##own", ownAttack.animation, 0, 999);
    if (!ownAttack.hits.empty())
        ui.slider("Recovery##own", ownAttack.recovery, 0, 90);
    static int i = 0, box = 0;
    if (const int count = static_cast<int>(ownAttack.hits.size()); count > 0)
    {
        i = (std::min)(i, count - 1);
        Hit &hit = ownAttack.hits[i];
        const std::string end = "##own" + std::to_string(i);
        choose("Hit##own", i, count, std::to_string(i + 1) + " of " + std::to_string(count));
        ui.slider("Windup" + end, hit.windup, 1, 90);
        ui.slider("Active" + end, hit.active, 1, 60);
        ui.slider("Damage" + end, hit.damage, 0, 100);
        ui.slider("Strength" + end, hit.strength, 0, 60);
        chooseKind("Height" + end, hit.height, heights, 3);
        chooseKind("Reaction" + end, hit.reaction, reactions, 5);
        editAnswer(end, hit.opponentAnimation);
        editBoxes("own" + std::to_string(i), hit.boxes, box);
        if (ui.button("Remove this hit" + end))
            ownAttack.hits.erase(ownAttack.hits.begin() + i);
    }
    ui.text(" ");
    if (ownAttack.hits.size() < 12 && ui.button("Add a hit"))
    {
        ownAttack.addHit().addHitBox(10);
        i = static_cast<int>(ownAttack.hits.size()) - 1;
    }
    const bool complete = player.animation.has(ownAttack.animation) &&
                          std::none_of(ownAttack.hits.begin(), ownAttack.hits.end(), [](const Hit &hit) { return hit.boxes.empty(); });
    if (!complete)
    {
        ui.text("It needs an animation that exists, and a hit box for each hit.");
        return;
    }
    if (ownAttack.hits.empty())
        ui.text("Without a hit it only plays the animation, once.");
    if (ui.button("Play##own"))
        start(Play::OwnAttack, 0);
    ui.textBox("Command", command);
    if (ui.button("Copy as code##own"))
        note = copied(whoOf(player), copy(codeOf(whoOf(player), ownAttack, command)));
}

void start()
{
    fighters.get(Fighter::Nagi).attack(0); /* so that attacks can be changed later */

    menus.main.add("WORKSHOP", "Watch and change animations and attacks", [] { open(); });

    events.everyFrame(everyFrame);
    events.matchStart([] {
        const bool again = std::exchange(loading, false);
        const bool own = opens.exchange(false);
        forget = true, opened = own || again;
        const std::lock_guard<std::mutex> hold(shared.lock);
        ours = own || again;
        if (!again)
            loadedWith.clear();
    });
    events.hit([](Player &attacker, Player &, int damage) {
        if (attacker.id == 1)
            ++hitsNow, damageNow += damage;
    });
    events.roundStart([] {
        if (shown)
            match.showBoxes = showBoxes, match.showCollision = showCollision;
    });
    events.draw([] {
        if (!shown)
            return;
        const bool ready = match.fighting && !match.paused;
        bool open = false; /* it can be folded with the arrow beside its name */
        ui.panel("Workshop (F8)", 10, 10, [&] {
            open = true;
            ui.tabs("pages", page, {"Fighter", "Animations", "Attacks", "Your own", "Body"});
            if (ready)
                timePart();
            ui.text(" ");
            Player &player = match.players[0];
            if (page == 0 || !ready)
                fightPart(ready);
            else if (page == 1)
                animationPart();
            else if (page == 2)
                attackPart(player);
            else if (page == 3)
                ownPart(player);
            else
                bodyPart(player);
        });
        if (ready)
            mouseCamera();
        covered = !open || draw.width < 1 ? 0.0f : (std::min)(400.0f / draw.width, 0.7f);
    });
    events.settings([] {
        bool now = shown;
        if (ui.checkbox("Show the workshop (F8)", now))
            shown = now;
    });
}
