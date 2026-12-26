/* Game MCP: a small MCP server in the running game, so that an AI like Claude can see it and control it.
 * Switch it on in F2 > Mods, then add it once:   claude mcp add --transport http bloody-roar http://127.0.0.1:8795/mcp
 *
 * Only programs on this PC can reach it, and web pages are refused. It has no way to touch memory card files.
 * All it does in the game runs on the game's thread: the server puts a job on a list and waits for its answer.
 * Build: drop this folder onto BuildMod.cmd. */
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#include "br4.h"
#include "json.h"

#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>

static std::atomic<bool> on{false};
static std::atomic<bool> closing{false};
static int port = 8795;

/* ---- jobs for the game's thread ---- */

struct Job
{
    std::function<Json()> run;
    std::promise<Json> answer;
};
static std::mutex lock;
static std::condition_variable wake;
static std::deque<std::shared_ptr<Job>> jobs;
static bool frozen = false; /* the game stands still and only does jobs */
static int steps = 0;       /* frames to run while frozen */
static std::atomic<uint64_t> frameNow{0};

/* What happened, for the tool "events". */
static std::deque<std::pair<int, std::string>> happened;
static int happenedCount = 0;

template <class... Parts>
static void note(const Parts &...parts)
{
    std::ostringstream line;
    line << std::boolalpha;
    ((line << parts), ...);
    const std::lock_guard<std::mutex> hold(lock);
    happened.emplace_back(++happenedCount, "frame " + std::to_string(frameNow) + ": " + line.str());
    if (happened.size() > 400)
        happened.pop_front();
}

static Json inGame(std::function<Json()> run)
{
    auto job = std::make_shared<Job>();
    job->run = std::move(run);
    std::future<Json> answer = job->answer.get_future();
    {
        const std::lock_guard<std::mutex> hold(lock);
        jobs.push_back(job);
    }
    wake.notify_all();
    if (answer.wait_for(std::chrono::seconds(10)) != std::future_status::ready)
        throw std::runtime_error("the game did not answer in 10 seconds");
    return answer.get();
}

/* ---- the buttons of the controllers ---- */

struct Held
{
    uint32_t buttons;
    int frames, wait;
};
static std::vector<Held> presses[2];
static uint32_t heldBefore[2]{};

static const std::vector<std::pair<const char *, Button>> buttonNames = {
    {"L2", Button::L2}, {"R2", Button::R2}, {"L1", Button::L1}, {"R1", Button::R1}, {"TRIANGLE", Button::Triangle}, {"CIRCLE", Button::Circle},
    {"CROSS", Button::Cross}, {"SQUARE", Button::Square}, {"SELECT", Button::Select}, {"L3", Button::L3}, {"R3", Button::R3},
    {"START", Button::Start}, {"UP", Button::Up}, {"RIGHT", Button::Right}, {"DOWN", Button::Down}, {"LEFT", Button::Left}};

static uint32_t buttonsOf(const std::string &text)
{
    uint32_t all = 0;
    std::istringstream parts(text);
    for (std::string one; std::getline(parts, one, '+');)
    {
        bool found = false;
        for (const auto &[name, button] : buttonNames)
            if (_stricmp(one.c_str(), name) == 0)
                all |= static_cast<uint32_t>(button), found = true;
        if (!found)
            throw std::runtime_error("there is no button " + one);
    }
    return all;
}

/* The game has read its controllers: ours on top. */
static void addButtons()
{
    constexpr uint32_t first = 0x3EE140, both = 0x3EE270;
    for (int i = 0; i < 2; ++i)
    {
        uint32_t held = 0;
        for (Held &one : presses[i])
            if (one.wait > 0)
                --one.wait;
            else
                held |= one.buttons, --one.frames;
        std::erase_if(presses[i], [](const Held &one) { return one.frames <= 0; });
        const uint32_t pressed = held & ~heldBefore[i], released = heldBefore[i] & ~held;
        heldBefore[i] = held;
        if (!held && !released)
            continue;
        for (const uint32_t at : {first + 76 * i, both})
        {
            const auto add = [&](uint32_t place, uint32_t buttons) { memory.write<uint32_t>(at + place, memory.read<uint32_t>(at + place) | buttons); };
            add(0xC, held), add(0x10, pressed), add(0x14, released), add(0x18, pressed);
        }
    }
}

/* ---- what the tools say about the game ---- */

static Json place(Position at) { return Json::array({Json(double(at.x)), Json(double(at.y)), Json(double(at.z))}); }

static const char *nameOfState(PlayerState state)
{
    constexpr const char *names[] = {"None", "Thrown", "Throwing", "Lying", "GettingUp", "SafeLanding", "Flying", "Hurt", "Dodging", "Guarding", "Attacking",
                                     "SideStepping", "Running", "WalkingForward", "WalkingBack", "Falling", "Jumping", "InAir", "Crouching", "Standing",
                                     "AttackHit", "AttackGuarded"};
    return names[static_cast<int>(state)];
}

static Json about(Player &player)
{
    if (!player)
        return Json();
    return Json::dict({{"id", player.id}, {"fighter", player.name}, {"computer", player.isComputer}, {"health", player.health}, {"maxHealth", player.maxHealth},
                       {"beast", player.beast}, {"maxBeast", player.maxBeast}, {"isBeast", player.isBeast}, {"knockedOut", player.knockedOut},
                       {"roundsWon", player.roundsWon}, {"lastDamage", player.lastDamage}, {"state", nameOfState(player.getState())}, {"action", player.action},
                       {"lastAction", player.lastAction}, {"animation", player.animation.number}, {"animationTime", double(player.animation.time)},
                       {"position", place(player.position)}, {"direction", player.direction}, {"distance", double(player.distance)}, {"strength", player.strength},
                       {"defense", player.defense}, {"weight", player.weight}, {"canThrow", player.canThrow}, {"comboCount", player.comboCount},
                       {"hitStun", player.hitStun}, {"guardStun", player.guardStun}, {"attackDamage", player.attack.damage},
                       {"framesUntilHit", player.attack.framesUntilHit}, {"framesHitting", player.attack.framesHitting},
                       {"address", static_cast<double>(player.address)}, {"hasPartner", static_cast<bool>(player.partner)}});
}

static Json gameInfo()
{
    Json info = Json::dict({{"screen", nameOf(global.screen)}, {"mode", nameOf(global.mode)}, {"paused", match.paused}, {"frozen", frozen},
                            {"frame", static_cast<double>(frameNow.load())}, {"rawState", game.rawState}, {"rawPhase", game.rawPhase}, {"rawMode", game.rawMode}});
    if (match.running)
    {
        static const char *const states[] = {"None", "Intro", "Fighting", "RoundOver", "MatchOver"};
        info.object["match"] = Json::dict({{"state", states[std::clamp(static_cast<int>(match.state), 0, 4)]}, {"round", match.round}, {"roundsToWin", match.roundsToWin},
                                           {"seconds", match.timer.seconds}, {"timerStopped", match.timer.stopped}, {"winner", match.winner}, {"comStrength", match.comStrength}});
        info.object["player1"] = about(match.players[0]);
        info.object["player2"] = about(match.players[1]);
        info.object["stage"] = Json::dict({{"number", stages.current.copyOf()}, {"walls", stage.walls.count}, {"part", stage.walls.part}, {"wind", double(stage.wind)},
                                           {"floorHeight", double(stage.floorHeight)}, {"ceiling", double(stage.ceiling)}, {"shadow", double(stage.light.shadow)},
                                           {"fogStart", double(stage.fog.start)}, {"fogFull", double(stage.fog.full)}});
        info.object["camera"] = Json::dict({{"mode", camera.mode}, {"distance", double(camera.distance)}, {"height", double(camera.height)}, {"tilt", double(camera.tilt)}, {"angle", double(camera.angle)}});
    }
    else
        for (int i = 1; i <= 2; ++i)
            if (const Cursor cursor = characterSelect.cursor(i); cursor.slot)
                info.object["cursor" + std::to_string(i)] = Json::dict({{"fighter", nameOf(cursor.fighter)}, {"costume", cursor.costume}});
    return info;
}

/* ---- "do": the parts of br4.h by their names ---- */

static Player &fighterOf(int who) { return who > 2 ? match.player(who - 2).partner : match.player(who); }

struct Given
{
    Player &player;
    const std::vector<Json> &all;
    int whole(size_t i, int otherwise = 0) const { return i < all.size() ? all[i].whole(otherwise) : otherwise; }
    float part(size_t i, float otherwise = 0) const { return i < all.size() ? static_cast<float>(all[i].num(otherwise)) : otherwise; }
    std::string text(size_t i) const { return i < all.size() ? all[i].str() : std::string(); }
    Color color(size_t i, Color otherwise = {}) const { return all.size() > i + 2 ? Color{whole(i), whole(i + 1), whole(i + 2), whole(i + 3, 255)} : otherwise; }
    Position spot(size_t i) const { return all.size() > i + 2 ? Position{part(i), part(i + 1), part(i + 2)} : player.bone(3); }
};
using Does = std::function<Json(const Given &)>;

static std::vector<Attached> attached; /* models on bones */
static std::vector<std::string> notes; /* texts drawn in the picture */

#define DO(...) [](const Given &given) -> Json { static_cast<void>(given); __VA_ARGS__; return "done"; }
#define GET(...) [](const Given &given) -> Json { static_cast<void>(given); return __VA_ARGS__; }
static const std::map<std::string, std::pair<const char *, Does>> actions = {
    {"player.health", {"value", DO(given.player.health = given.whole(0))}},
    {"player.maxHealth", {"value", DO(given.player.maxHealth = given.whole(0))}},
    {"player.beast", {"value", DO(given.player.beast = given.whole(0))}},
    {"player.heal", {"amount", DO(given.player.heal(given.whole(0)))}},
    {"player.hurt", {"amount", DO(given.player.hurt(given.whole(0)))}},
    {"player.addBeast", {"amount", DO(given.player.addBeast(given.whole(0)))}},
    {"player.healthToBeast", {"amount", DO(given.player.healthToBeast(given.whole(0)))}},
    {"player.knockOut", {"", DO(given.player.knockOut())}},
    {"player.beastMode", {"on, quiet", DO(given.player.beastMode(given.whole(0, 1) != 0, given.whole(1) != 0))}},
    {"player.strength", {"value", DO(given.player.strength = given.whole(0, 256))}},
    {"player.defense", {"value", DO(given.player.defense = given.whole(0, 256))}},
    {"player.weight", {"value", DO(given.player.weight = given.whole(0))}},
    {"player.position", {"x, y, z", DO(given.player.position = given.spot(0))}},
    {"player.direction", {"0 to 65535", DO(given.player.direction = given.whole(0))}},
    {"player.launch", {"up, forward", DO(given.player.launch(given.part(0), given.part(1)))}},
    {"player.startOwnAttack", {"animation, bone, windup, active, damage, strength, recovery, reaction (0 normal, 1 stagger, 2 launch, 3 away, 4 slam), hitsAt in frames (-1 = as it is), hits", DO({
        Attack attack;
        attack.animation = given.whole(0);
        attack.recovery = given.whole(6, 20);
        for (int i = 0; i < given.whole(9, 1); ++i)
        {
            Hit &hit = attack.addHit();
            hit.windup = given.whole(2, 10), hit.active = given.whole(3, 3), hit.damage = given.whole(4, 10), hit.strength = given.whole(5, 10);
            hit.reaction = static_cast<HitReaction>(given.whole(7)), hit.hitsAt = i ? -1 : given.part(8, -1);
            hit.addHitBox(given.whole(1, 10));
        }
        given.player.startAttack(attack);
    })}},
    {"player.startAttack", {"attack", DO(given.player.startAttack(given.whole(0)))}},
    {"player.startAction", {"action", DO(given.player.startAction(given.whole(0)))}},
    {"player.comboCount", {"value", DO(given.player.comboCount = given.whole(0))}},
    {"player.hitStun", {"frames", DO(given.player.hitStun = given.whole(0))}},
    {"player.guardStun", {"frames", DO(given.player.guardStun = given.whole(0))}},
    {"player.bone", {"number", GET(place(given.player.bone(given.whole(0))))}},
    {"player.specialMoves", {"", [](const Given &given) -> Json {
         Json all = Json::array();
         for (const SpecialMove &one : given.player.specialMoves)
             all.list.push_back(Json(std::to_string(one.attack) + ": " + one.input + ", " + std::to_string(one.frames) + " frames" + (one.needsBeast ? ", beast" : "")));
         return all;
     }}},
    {"player.input.last", {"", [](const Given &given) -> Json {
         Json all = Json::array();
         for (const Input &one : given.player.input.last)
             all.list.push_back(static_cast<int>(br4::detail::bitsOf(one.buttons)));
         return all;
     }}},
    {"player.input.block", {"on", DO(given.player.input.block(given.whole(0, 1) != 0))}},
    {"player.input.vibrate", {"motor, frames, strength", DO(given.player.input.vibrate(given.whole(0), given.whole(1), given.whole(2)))}},
    {"player.animation.play", {"number, mix seconds", DO(given.player.animation.play(given.whole(0), given.part(1)))}},
    {"player.animation.speed", {"times", DO(given.player.animation.speed = given.part(0, 1))}},
    {"player.animation.paused", {"on", DO(given.player.animation.paused = given.whole(0, 1) != 0)}},
    {"player.animation.mirrored", {"on", DO(given.player.animation.mirrored = given.whole(0, 1) != 0)}},
    {"player.effects.flash", {"red, green, blue", DO(given.player.effects.flash(given.color(0)))}},
    {"player.effects.aura", {"red, green, blue", DO(given.player.effects.aura(given.color(0), {0, 0, 0, 0}))}},
    {"player.effects.vanish", {"frames", DO(given.player.effects.vanish(given.whole(0, 30)))}},
    {"player.effects.appear", {"frames", DO(given.player.effects.appear(given.whole(0, 30)))}},
    {"player.looks.bigHead", {"on", DO(given.player.looks.bigHead = given.whole(0, 1) != 0)}},
    {"player.looks.small", {"on", DO(given.player.looks.small = given.whole(0, 1) != 0)}},
    {"player.looks.bigHands", {"on", DO(given.player.looks.bigHands = given.whole(0, 1) != 0)}},
    {"player.looks.boneSize", {"bone, size, frames", DO(given.player.looks.boneSize(given.whole(0), given.part(1, 1), given.whole(2, 1)))}},
    {"player.looks.attachModel", {"path of an .obj, bone, right, up, forward, turn x, turn y, turn z, size; gives its number for hat.set", GET([&] {
        attached.push_back(given.player.looks.attachModel(given.text(0), given.whole(1, 6)).move(given.part(2), given.part(3), given.part(4)).turn(given.part(5), given.part(6), given.part(7)).size(given.part(8, 1)));
        return Json(static_cast<int>(attached.size()) - 1);
    }())}},
    {"hat.set", {"number, right, up, forward, turn x, turn y, turn z, size, shown, on beast", DO(if (const size_t i = static_cast<size_t>(given.whole(0)); i < attached.size()) {
        attached[i].move(given.part(1), given.part(2), given.part(3)).turn(given.part(4), given.part(5), given.part(6)).size(given.part(7, 1)).onBeast(given.whole(9, 1) != 0);
        given.whole(8, 1) ? attached[i].show() : attached[i].hide();
    })}},
    {"hat.remove", {"number", DO(if (const size_t i = static_cast<size_t>(given.whole(0)); i < attached.size()) attached[i].remove())}},
    {"player.setPartner", {"number of a fighter (0 = nobody), costume; from the next fight on", DO(given.player.setPartner(static_cast<Fighter>(given.whole(0)), given.whole(1)))}},
    {"player.input.copy", {"on; for a partner: presses what its player presses", DO(given.player.input.copy(given.whole(0, 1) != 0))}},
    {"player.looks.loosePart", {"part, moves", DO(given.player.looks.loosePart(given.whole(0), given.whole(1) != 0))}},
    {"player.abilities.punchDamage", {"on", DO(given.player.abilities.punchDamage = given.whole(0, 1) != 0)}},
    {"player.abilities.airCancel", {"on", DO(given.player.abilities.airCancel = given.whole(0, 1) != 0)}},
    {"player.abilities.hyperJump", {"on", DO(given.player.abilities.hyperJump = given.whole(0, 1) != 0)}},
    {"match.timer.stopped", {"on", DO(match.timer.stopped = given.whole(0, 1) != 0)}},
    {"match.speed.freeze", {"frames", DO(match.speed.freeze(given.whole(0, 30)))}},
    {"match.speed.slowMotion", {"speed, frames", DO(match.speed.slowMotion(given.part(0, 0.5f), given.whole(1)))}},
    {"match.speed.stopSlowMotion", {"", DO(match.speed.stopSlowMotion())}},
    {"match.showBoxes", {"on", DO(match.showBoxes = given.whole(0, 1) != 0)}},
    {"match.comStrength", {"value", DO(match.comStrength = given.whole(0))}},
    {"match.quit", {"", DO(match.quit())}},
    {"match.loadFight", {"stage, fighter 1, fighter 2 (numbers of a fighter), computer plays 1, computer plays 2, health 1, health 2, rounds, time, costume 1, costume 2; starts the fight", [](const Given &given) -> Json {
         MatchSetup setup;
         setup.stage = given.whole(0, setup.stage);
         for (int i = 0; i < 2; ++i)
         {
             setup.fighters[i] = static_cast<Fighter>(given.whole(1 + i, static_cast<int>(setup.fighters[i])));
             setup.computer[i] = given.whole(3 + i, setup.computer[i]) != 0;
             setup.handicap[i] = given.whole(5 + i, setup.handicap[i]);
             setup.costumes[i] = given.whole(9 + i, 0);
         }
         setup.rounds = given.whole(7, setup.rounds), setup.time = given.whole(8, setup.time);
         return Json::dict({{"done", Json(match.loadFight(setup))}});
     }}},
    {"match.arcade.opponents", {"", [](const Given &) -> Json {
         Json all = Json::array();
         for (const Opponent &one : match.arcade.opponents)
             all.list.push_back(Json(std::string(nameOf(one.fighter)) + ", stage " + std::to_string(one.stage)));
         return Json::dict({{"opponents", all}, {"current", match.arcade.current}});
     }}},
    {"stage.wind", {"strength", DO(stage.wind = given.part(0))}},
    {"stage.ceiling", {"meters", DO(stage.ceiling = given.part(0))}},
    {"stage.floorAt", {"x, z", GET(double(stage.floorAt(given.part(0), given.part(1))))}},
    {"stage.hideThings", {"", DO(stage.hideThings())}},
    {"stage.showThings", {"", DO(stage.showThings())}},
    {"stage.light.color", {"red, green, blue", DO(stage.light.color = given.color(0))}},
    {"stage.light.shadow", {"0 to 1", DO(stage.light.shadow = given.part(0, 0.3f))}},
    {"stage.fog.color", {"red, green, blue", DO(stage.fog.color = given.color(0))}},
    {"stage.fog.distances", {"start, full", DO(stage.fog.start = given.part(0); stage.fog.full = given.part(1))}},
    {"stage.walls.breakOut", {"", GET(stage.walls.breakOut())}},
    {"stage.walls.reset", {"", DO(stage.walls.reset())}},
    {"camera.distance", {"times", DO(camera.distance = given.part(0, 1))}},
    {"camera.height", {"times", DO(camera.height = given.part(0, 1))}},
    {"camera.tilt", {"degrees", DO(camera.tilt = given.part(0))}},
    {"camera.angle", {"degrees", DO(camera.angle = given.part(0))}},
    {"camera.mode", {"0 to 4", DO(camera.mode = given.whole(0, 3))}},
    {"camera.shake", {"", DO(camera.shake())}},
    {"camera.circle", {"frames: a test of playPath around the player", [](const Given &given) -> Json {
         const Position middle = given.player.bone(3);
         std::vector<CameraPoint> points;
         for (int i = 0; i <= 8; ++i)
             points.push_back({{middle.x + 3 * std::cos(i * 0.785f), middle.y + 1, middle.z + 3 * std::sin(i * 0.785f)}, middle});
         camera.playPath(points, given.whole(0, 180));
         return "done";
     }}},
    {"effects.spark", {"x, y, z, strength", DO(effects.spark(given.spot(0), given.whole(3, 30)))}},
    {"effects.trail", {"bone, red, green, blue, frames, size", DO(effects.trail(given.player, given.whole(0, 10), Color::rgb(given.whole(1, 255), given.whole(2, 255), given.whole(3, 255)), given.whole(4, 20), given.part(5, 0.7f)))}},
    {"effects.wave", {"x, y, z, red, green, blue, size, frames", DO(effects.wave(given.spot(0), Color::rgb(given.whole(3, 255), given.whole(4, 255), given.whole(5, 255)), given.part(6, 1), given.whole(7, 20)))}},
    {"effects.particles", {"file, number, x, y, z", DO(effects.particles(given.whole(0), given.whole(1), given.spot(2)))}},
    {"picture.effects.tint", {"red, green, blue, opacity", DO(picture.effects.tint(given.color(0)))}},
    {"picture.effects.fadeOut", {"frames, red, green, blue", DO(picture.effects.fadeOut(given.whole(0, 30), given.color(1, {0, 0, 0})))}},
    {"picture.effects.fadeIn", {"frames, red, green, blue", DO(picture.effects.fadeIn(given.whole(0, 30), given.color(1, {0, 0, 0})))}},
    {"picture.effects.flash", {"start, gone, red, green, blue", DO(picture.effects.flash(given.whole(0), given.whole(1, 5), given.color(2)))}},
    {"picture.effects.afterimage", {"start, gone", DO(picture.effects.afterimage(given.whole(0), given.whole(1, 30)))}},
    {"picture.text", {"text to keep on the screen, nothing takes all away", DO(if (given.text(0).empty()) notes.clear(); else notes.push_back(given.text(0)))}},
    {"sound.music.play", {"number", DO(sound.music.play(given.whole(0)))}},
    {"sound.music.stop", {"", DO(sound.music.stop())}},
    {"sound.music.pause", {"", DO(sound.music.pause())}},
    {"sound.music.resume", {"", DO(sound.music.resume())}},
    {"sound.music.fade", {"", DO(sound.music.fade())}},
    {"sound.music.volume", {"percent", DO(sound.music.volume = given.whole(0))}},
    {"sound.effects.play", {"number", DO(sound.effects.play(given.whole(0)))}},
    {"sound.effects.stop", {"number", DO(sound.effects.stop(given.whole(0, -1)))}},
    {"sound.effects.isPlaying", {"number", GET(sound.effects.isPlaying(given.whole(0)))}},
    {"sound.voices.play", {"number", DO(sound.voices.play(given.whole(0)))}},
    {"sound.echo.start", {"kind, strength", DO(sound.echo.start(given.whole(0), given.whole(1)))}},
    {"sound.echo.stop", {"", DO(sound.echo.stop())}},
    {"hud.hide", {"", DO(hud.hide())}},
    {"hud.show", {"", DO(hud.show())}},
    {"game.random", {"from, to", GET(game.random(given.whole(0), given.whole(1)))}},
    {"game.randomSeed", {"number", DO(game.randomSeed(given.whole(0)))}},
    {"misc.playVideo", {"0 logo, 1 intro", DO(misc.playVideo(given.whole(0)))}},
};
#undef DO
#undef GET

/* ---- the tools ---- */

static Json sayText(const std::string &text, bool wrong = false)
{
    return Json::dict({{"content", Json::array({Json::dict({{"type", "text"}, {"text", text}})})}, {"isError", wrong}});
}

static std::string base64(const std::string &from)
{
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < from.size(); i += 3)
    {
        uint32_t three = 0;
        for (size_t k = 0; k < 3; ++k)
            three = three << 8 | (i + k < from.size() ? static_cast<unsigned char>(from[i + k]) : 0);
        for (size_t k = 0; k < 4; ++k)
            out += i + k > from.size() ? '=' : letters[three >> (18 - 6 * k) & 63];
    }
    return out;
}

/* The game saves its picture when a file asks for it (PS2X_SHOT_REQUEST). */
static std::string shotRequest, shotFile;

static Json screenshot(bool window)
{
    std::error_code error;
    const auto file = std::filesystem::u8path(shotFile), request = std::filesystem::u8path(shotRequest);
    std::filesystem::remove(file, error);
    std::ofstream(request, std::ios::trunc) << (window ? "window:" : "") << shotFile;
    std::string all;
    for (int i = 0; i < 100 && all.empty(); ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (std::filesystem::exists(request, error) || !std::filesystem::exists(file, error))
            continue;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::ifstream in(file, std::ios::binary);
        all.assign(std::istreambuf_iterator<char>(in), {});
    }
    if (all.empty())
        throw std::runtime_error("no picture came");
    return Json::dict({{"content", Json::array({Json::dict({{"type", "image"}, {"data", base64(all)}, {"mimeType", "image/png"}})})}});
}

/* Waits until so many frames have run, counted from a frame. */
static void waitFrames(int count, uint64_t from = frameNow)
{
    const uint64_t until = from + static_cast<uint64_t>(std::clamp(count, 0, 3600));
    const auto latest = std::chrono::steady_clock::now() + std::chrono::seconds(90);
    while (frameNow < until && !closing && std::chrono::steady_clock::now() < latest)
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
}

/* Runs so many frames, also while the game stands still. */
static void runFrames(int count)
{
    const uint64_t from = frameNow;
    {
        const std::lock_guard<std::mutex> hold(lock);
        if (frozen)
            steps = count;
    }
    wake.notify_all();
    waitFrames(count, from);
}

static Json property(const char *type, const std::string &text) { return Json::dict({{"type", type}, {"description", text}}); }

static Json tools()
{
    const auto tool = [](const char *name, const std::string &text, std::map<std::string, Json> given, std::vector<Json> needed = {}) {
        return Json::dict({{"name", name}, {"description", text},
                           {"inputSchema", Json::dict({{"type", "object"}, {"properties", Json::dict(std::move(given))}, {"required", Json::array(std::move(needed))}})}});
    };
    std::string names;
    for (const auto &[name, what] : actions)
        names += "\n" + name + "(" + what.first + ")";
    const Json player = property("integer", "1 or 2; 1 if left out. 3 and 4 are their partners");
    return Json::array({
        tool("game_info", "What the game does now: screen, mode, match, both fighters, stage and camera.", {}),
        tool("screenshot", "The game's picture now.", {{"window", property("boolean", "the whole window, with the overlays of mods")}}),
        tool("press_buttons", "Presses buttons of a controller and waits until they are let go. steps: one after the other, buttons that belong together with a +, like CROSS or DOWN+SQUARE. "
                              "L1 L2 L3 R1 R2 R3 TRIANGLE CIRCLE CROSS SQUARE SELECT START UP DOWN LEFT RIGHT.",
             {{"steps", Json::dict({{"type", "array"}, {"items", Json::dict({{"type", "string"}})}})}, {"frames", property("integer", "how long each is held, 4 if left out")},
              {"gap", property("integer", "frames between two steps, 6 if left out")}, {"player", player}}, {"steps"}),
        tool("fight_input", "Lets a fighter do a written input like 236P or 6P K, as on a number pad, always as if it looks right. P K B G are punch, kick, beast, guard.",
             {{"input", property("string", "like 236P")}, {"player", player}, {"frames", property("integer", "how long each step is held, 3 if left out")}}, {"input"}),
        tool("wait", "Waits a number of frames (60 a second), or until a screen or match state is there.",
             {{"frames", property("integer", "how many, or how long to wait at most")}, {"screen", property("string", "like fight or character select")},
              {"state", property("string", "of the match: Intro, Fighting, RoundOver, MatchOver")}}),
        tool("freeze", "Stands the whole game still, lets it go on, or runs some frames of it. Everything else still works.",
             {{"on", property("boolean", "true: stand still")}, {"step", property("integer", "frames to run, then stand still again")}}),
        tool("events", "What happened in the game since the last call: hits, guards, moves, rounds, screens, sounds.", {{"after", property("integer", "only those with a higher number")}}),
        tool("do", "Uses a part of the modding API (br4.h). name is one of these, with the values it takes:" + names,
             {{"name", property("string", "like player.heal")}, {"values", Json::dict({{"type", "array"}, {"items", Json::dict()}})}, {"player", player}}, {"name"}),
        tool("read_memory", "Reads the PS2's memory.", {{"address", property("string", "like 0x3FEED0")}, {"count", property("integer", "how many numbers, up to 256; 1 if left out")},
              {"type", property("string", "int, uint, short, byte, float or text")}}, {"address"}),
        tool("write_memory", "Writes numbers into the PS2's memory.", {{"address", property("string", "like 0x3FEF20")}, {"values", Json::dict({{"type", "array"}, {"items", Json::dict()}})},
              {"type", property("string", "int, short, byte or float")}}, {"address", "values"}),
        tool("call_function", "Runs a function of the game that does not wait for anything, and gives what it returns.",
             {{"address", property("string", "like 0x13A648")}, {"numbers", Json::dict({{"type", "array"}, {"items", Json::dict()}})}, {"decimals", Json::dict({{"type", "array"}, {"items", Json::dict()}})}},
             {"address"}),
    });
}

static std::vector<InputStep> stepsOf(const std::string &input, int frames)
{
    std::vector<InputStep> steps;
    std::vector<FightButton> ways;
    for (const auto &part : br4::detail::parseInput(input))
    {
        ways.clear();
        int last = 0;
        for (const int way : part.ways)
        {
            if (way == last)
                steps.push_back({frames, {}});
            last = way;
            ways.clear();
            if (way % 3 == 0) ways.push_back(FightButton::Forward);
            if (way % 3 == 1) ways.push_back(FightButton::Back);
            if (way >= 7) ways.push_back(FightButton::Up);
            if (way <= 3) ways.push_back(FightButton::Down);
            steps.push_back({frames, ways});
        }
        if (part.buttons)
        {
            std::vector<FightButton> all = ways;
            for (const FightButton one : br4::detail::buttonsOf(part.buttons))
                all.push_back(one);
            steps.push_back({frames, all});
            steps.push_back({frames, {}});
        }
    }
    return steps;
}

static Json runTool(const std::string &name, const Json &given)
{
    const int who = std::clamp(given["player"].whole(1), 1, 4);
    if (name == "game_info")
        return sayText(inGame(gameInfo).dump());
    if (name == "screenshot")
        return screenshot(given["window"].num() != 0);
    if (name == "press_buttons")
    {
        const int frames = std::clamp(given["frames"].whole(4), 1, 600), gap = std::clamp(given["gap"].whole(6), 1, 600);
        std::vector<Held> all;
        int wait = 0;
        if (given["steps"].list.empty())
            throw std::runtime_error("steps is missing, like [\"DOWN\", \"CROSS\"]");
        for (const Json &one : given["steps"].list)
            all.push_back({buttonsOf(one.str()), frames, wait}), wait += frames + gap;
        inGame([all, who] { return presses[(who - 1) & 1].insert(presses[(who - 1) & 1].end(), all.begin(), all.end()), Json(true); });
        runFrames(wait);
        return sayText("done");
    }
    if (name == "fight_input")
    {
        const std::vector<InputStep> steps = stepsOf(given["input"].str(), std::clamp(given["frames"].whole(3), 1, 60));
        inGame([steps, who] { return fighterOf(who).input.play(steps), Json(true); });
        runFrames(static_cast<int>(steps.size()) * given["frames"].whole(3));
        return sayText("done");
    }
    if (name == "wait")
    {
        const std::string screen = given["screen"].str(), state = given["state"].str();
        if (screen.empty() && state.empty())
            runFrames(given["frames"].whole(60));
        else
        {
            const uint64_t until = frameNow + static_cast<uint64_t>(std::clamp(given["frames"].whole(1800), 1, 3600));
            for (;;)
            {
                const Json now = inGame(gameInfo);
                if ((screen.empty() || now["screen"].str() == screen) && (state.empty() || now["match"]["state"].str() == state))
                    break;
                if (frameNow >= until)
                    return sayText("it did not come; the screen is " + now["screen"].str(), true);
                runFrames(5);
            }
        }
        return sayText("frame " + std::to_string(frameNow));
    }
    if (name == "freeze")
    {
        const int step = std::clamp(given["step"].whole(0), 0, 3600);
        const uint64_t from = frameNow;
        {
            const std::lock_guard<std::mutex> hold(lock);
            frozen = step > 0 || !given.has("on") || given["on"].num() != 0, steps = step;
        }
        wake.notify_all();
        if (step)
            waitFrames(step, from);
        return sayText("frame " + std::to_string(frameNow));
    }
    if (name == "events")
    {
        static int last = 0;
        const std::lock_guard<std::mutex> hold(lock);
        const int after = given.has("after") ? given["after"].whole() : last;
        std::string all;
        for (const auto &[number, text] : happened)
            if (number > after)
                all += std::to_string(number) + ". " + text + "\n";
        last = happenedCount;
        return sayText(all.empty() ? "nothing" : all);
    }
    if (name == "do")
    {
        const auto found = actions.find(given["name"].str());
        if (found == actions.end())
            return sayText("there is no " + given["name"].str(), true);
        const std::vector<Json> values = given["values"].list;
        return sayText(inGame([found, values, who] { return found->second.second(Given{fighterOf(who), values}); }).dump());
    }
    const uint32_t address = given["address"].address();
    const std::string type = given["type"].str("int");
    if (name == "read_memory")
        return sayText(inGame([&] {
            if (type == "text")
                return Json(memory.text(address, 255));
            Json all = Json::array();
            for (int i = 0; i < std::clamp(given["count"].whole(1), 1, 256); ++i)
                all.list.push_back(type == "float"   ? Json(double(memory.read<float>(address + 4 * i)))
                                   : type == "short" ? Json(int(memory.read<int16_t>(address + 2 * i)))
                                   : type == "byte"  ? Json(int(memory.read<uint8_t>(address + i)))
                                   : type == "uint"  ? Json(double(memory.read<uint32_t>(address + 4 * i)))
                                                     : Json(memory.read<int>(address + 4 * i)));
            return all;
        }).dump());
    if (name == "write_memory")
    {
        inGame([&] {
            uint32_t at = address;
            for (const Json &one : given["values"].list)
                if (type == "float")
                    memory.write<float>(at, static_cast<float>(one.num())), at += 4;
                else if (type == "short")
                    memory.write<int16_t>(at, static_cast<int16_t>(one.address())), at += 2;
                else if (type == "byte")
                    memory.write<uint8_t>(at, static_cast<uint8_t>(one.address())), at += 1;
                else
                    memory.write<uint32_t>(at, one.kind == Json::Kind::Text ? one.address() : static_cast<uint32_t>(static_cast<int64_t>(one.num()))), at += 4;
            return Json(true);
        });
        return sayText("done");
    }
    if (name == "call_function")
        return sayText(inGame([&]() -> Json {
            uint64_t numbers[8]{}, result = 0;
            float decimals[8]{}, decimal = 0;
            int count = 0, parts = 0;
            for (const Json &one : given["numbers"].list)
                if (count < 8)
                    numbers[count++] = one.kind == Json::Kind::Text ? one.address() : static_cast<uint64_t>(static_cast<int64_t>(one.num()));
            for (const Json &one : given["decimals"].list)
                if (parts < 8)
                    decimals[parts++] = static_cast<float>(one.num());
            if (!hooks.api()->call_now(address, numbers, count, decimals, parts, &result, &decimal))
                return "it did not run to its end";
            return Json::dict({{"number", static_cast<int>(result)}, {"decimal", double(decimal)}});
        }).dump());
    return sayText("there is no tool " + name, true);
}

/* ---- MCP over HTTP ---- */

static Json answerTo(const Json &asked)
{
    const std::string method = asked["method"].str();
    Json out = Json::dict({{"jsonrpc", "2.0"}, {"id", asked["id"]}});
    if (method == "initialize")
        out.object["result"] = Json::dict({{"protocolVersion", asked["params"]["protocolVersion"].str("2025-06-18")}, {"capabilities", Json::dict({{"tools", Json::dict()}})},
                                           {"serverInfo", Json::dict({{"name", "bloody-roar"}, {"version", "1.0"}})},
                                           {"instructions", "Controls the running game Bloody Roar 4. Start with game_info or a screenshot."}});
    else if (method == "ping")
        out.object["result"] = Json::dict();
    else if (method == "tools/list")
        out.object["result"] = Json::dict({{"tools", tools()}});
    else if (method == "tools/call")
    {
        try
        {
            out.object["result"] = runTool(asked["params"]["name"].str(), asked["params"]["arguments"]);
        }
        catch (const std::exception &problem)
        {
            out.object["result"] = sayText(problem.what(), true);
        }
    }
    else
        out.object["error"] = Json::dict({{"code", -32601}, {"message", "no method " + method}});
    return out;
}

static void reply(SOCKET client, const char *status, const std::string &body)
{
    const std::string all = std::string("HTTP/1.1 ") + status + "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
    for (size_t sent = 0; sent < all.size();)
    {
        const int now = send(client, all.data() + sent, static_cast<int>(std::min<size_t>(all.size() - sent, 1 << 20)), 0);
        if (now <= 0)
            return;
        sent += static_cast<size_t>(now);
    }
}

static void serve(SOCKET client)
{
    const DWORD patience = 5000;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&patience), sizeof patience);
    std::string all;
    size_t head = std::string::npos, length = 0;
    char part[8192];
    while (all.size() < (4u << 20) && (head == std::string::npos || all.size() < head + 4 + length))
    {
        const int got = recv(client, part, sizeof part, 0);
        if (got <= 0)
            return;
        all.append(part, static_cast<size_t>(got));
        if (head != std::string::npos || (head = all.find("\r\n\r\n")) == std::string::npos)
            continue;
        std::string lines = all.substr(0, head);
        for (char &one : lines)
            one = static_cast<char>(std::tolower(static_cast<unsigned char>(one)));
        if (const size_t at = lines.find("\r\ncontent-length:"); at != std::string::npos)
            length = std::strtoul(lines.c_str() + at + 17, nullptr, 10);
        /* A web page in a browser says where it is from, or asks for another name than this PC's: no. */
        const size_t host = lines.find("\r\nhost:");
        const std::string name = host == std::string::npos ? "" : lines.substr(host + 7, lines.find("\r\n", host + 2) - host - 7);
        if (lines.find("\r\norigin:") != std::string::npos || (name.find("127.0.0.1") == std::string::npos && name.find("localhost") == std::string::npos))
            return reply(client, "403 Forbidden", "{}");
        if (lines.compare(0, 5, "post ") != 0)
            return reply(client, "405 Method Not Allowed", "{}");
        if (length > (4u << 20))
            return reply(client, "413 Content Too Large", "{}");
    }
    try
    {
        const Json asked = Json::parse(all.substr(head + 4, length));
        if (!asked.has("id")) /* only tells something */
            return reply(client, "202 Accepted", "");
        reply(client, "200 OK", answerTo(asked).dump());
    }
    catch (const std::exception &problem)
    {
        reply(client, "400 Bad Request", Json::dict({{"jsonrpc", "2.0"}, {"id", Json()}, {"error", Json::dict({{"code", -32700}, {"message", problem.what()}})}}).dump());
    }
}

static std::thread server;

static void listenForever()
{
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
        return;
    while (!closing)
    {
        if (!on)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        const SOCKET door = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in here{};
        here.sin_family = AF_INET, here.sin_port = htons(static_cast<u_short>(port));
        here.sin_addr.s_addr = htonl(INADDR_LOOPBACK); /* only this PC */
        const BOOL alone = TRUE;
        setsockopt(door, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char *>(&alone), sizeof alone);
        if (bind(door, reinterpret_cast<sockaddr *>(&here), sizeof here) != 0 || listen(door, 4) != 0)
        {
            note("port ", port, " is taken");
            closesocket(door);
            std::this_thread::sleep_for(std::chrono::seconds(3));
            continue;
        }
        while (on && !closing)
        {
            fd_set waiting;
            FD_ZERO(&waiting);
            FD_SET(door, &waiting);
            const timeval little{0, 200000};
            if (select(0, &waiting, nullptr, nullptr, &little) <= 0)
                continue;
            const SOCKET client = accept(door, nullptr, nullptr);
            if (client == INVALID_SOCKET)
                continue;
            serve(client);
            shutdown(client, SD_SEND);
            closesocket(client);
        }
        closesocket(door);
    }
    WSACleanup();
}

/* ---- the mod ---- */

static void save() { std::ofstream(std::filesystem::u8path(global.modFolder + "mcp.ini")) << "on " << on.load() << "\nport " << port << "\n"; }

/* Once per frame on the game's thread: the jobs, and standing still. */
static void everyFrame()
{
    std::unique_lock<std::mutex> hold(lock);
    for (;;)
    {
        while (!jobs.empty())
        {
            const std::shared_ptr<Job> job = jobs.front();
            jobs.pop_front();
            hold.unlock();
            try
            {
                job->answer.set_value(job->run());
            }
            catch (...)
            {
                job->answer.set_exception(std::current_exception());
            }
            hold.lock();
        }
        if (!frozen || closing || !on)
            break;
        if (steps > 0)
        {
            --steps;
            break;
        }
        wake.wait_for(hold, std::chrono::milliseconds(100));
    }
    hold.unlock();
    ++frameNow;
    for (size_t i = 0; i < notes.size(); ++i)
        picture.text(320, 200 + 24.0f * static_cast<float>(i), notes[i], colors.yellow, 1, true, Align::Center);
}

void start()
{
    std::ifstream file(std::filesystem::u8path(global.modFolder + "mcp.ini"));
    for (std::string key; file >> key;)
    {
        int value = 0;
        file >> value;
        if (key == "on")
            on = value != 0;
        if (key == "port" && value > 1023 && value < 65536)
            port = value;
    }
    shotFile = global.modFolder + "picture.png";
    if (const char *given = std::getenv("PS2X_SHOT_REQUEST"); given && *given)
        shotRequest = given;
    else
        _putenv_s("PS2X_SHOT_REQUEST", (shotRequest = global.modFolder + "picture.req").c_str());

    events.everyFrame(everyFrame);
    hooks.after(0x106CB8, addButtons);

    events.screenChange([] { note("screen ", global.screen, ", mode ", global.mode); });
    events.matchStart([] { note("the match starts"); });
    events.roundIntro([] { note("round ", match.round); });
    events.roundStart([] { note("fight"); });
    events.roundEnd([] { note("the round is over"); });
    events.matchEnd([] { note("the match is over, player ", match.winner, " won"); });
    events.matchLeft([] { note("the match is left"); });
    events.hit([](Player &attacker, Player &victim, int damage) { note("player ", attacker.id, " hits player ", victim.id, ", damage ", damage); });
    events.guard([](Player &attacker, Player &victim) { note("player ", victim.id, " guards player ", attacker.id); });
    events.knockOut([](Player &player) { note("player ", player.id, " is knocked out"); });
    events.throwStart([](Player &attacker, Player &) { note("player ", attacker.id, " throws"); });
    events.attackStart([](Player &player, int attack) { note("player ", player.id, " starts attack ", attack); });
    events.beastChange([](Player &player) { note("player ", player.id, player.isBeast ? " is a beast" : " is human again"); });
    events.specialMove([](Player &player, SpecialMove move) { note("player ", player.id, " did ", move.input, ", attack ", move.attack); });
    events.wallHit([](WallHit &hit) { note("a wall is hit, damage ", hit.damage, hit.strong ? ", strong" : ""); });
    events.wallBreak([] { note("a wall breaks"); });

    events.settings([] {
        bool now = on;
        if (ui.checkbox("Let programs on this PC see and control the game", now))
            on = now, save();
        ui.text(now ? "Address: http://127.0.0.1:" + std::to_string(port) + "/mcp" : std::string("It is off."));
        ui.text("For Claude Code, once: claude mcp add --transport http bloody-roar http://127.0.0.1:" + std::to_string(port) + "/mcp");
    });
    events.closing([] {
        closing = true;
        wake.notify_all();
        if (server.joinable())
            server.join();
    });
    server = std::thread(listenForever);
}
