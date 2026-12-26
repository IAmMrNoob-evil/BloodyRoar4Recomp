/* Example mod: reads the fight. During a fight it shows a small panel at the bottom of the window with the round,
 * the timer and both fighters' health, beast gauge and rounds won, and it writes each change to the log: rounds
 * starting, knock-outs, the winner, the game's own phase numbers, and each change of screen.
 * Its settings in F2 > Mods can hide the panel or the phase lines.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <format>

static bool showPanel = true;
static bool logPhases = true;
static int lastPhase = -1;

static std::string stateName(MatchState state)
{
    switch (state)
    {
    case MatchState::Intro: return "intro";
    case MatchState::Fighting: return "fighting";
    case MatchState::RoundOver: return "round over";
    case MatchState::MatchOver: return "match over";
    default: return "no fight";
    }
}

static void logScreen()
{
    std::string line = std::string("screen: ") + nameOf(global.screen);
    if (global.mode != Mode::None)
        line += std::string(" (") + nameOf(global.mode) + ")";
    if (match.paused)
        line += ", paused";
    print(line);
}

static void drawBar(float x, float y, float width, int value, int most, Color color)
{
    draw.box(x, y, width, 6, Color{40, 40, 40, 220});
    draw.box(x, y, most > 0 ? width * value / most : 0, 6, color);
}

static void drawFighter(const Player &player, float x, float y)
{
    draw.text(x, y, std::format("P{} {}  health {}/{}  beast {}/{}  wins {}{}", player.id, player.name, player.health, player.maxHealth,
                                player.beast, player.maxBeast, player.roundsWon, player.knockedOut ? "  KO" : ""));
    drawBar(x, y + 18, 200, player.health, player.maxHealth, Color{240, 140, 40});
    drawBar(x + 210, y + 18, 120, player.beast, player.maxBeast, Color{60, 140, 255});
}

void start()
{
    Player &p1 = match.players[0], &p2 = match.players[1];

    events.screenChange(logScreen);
    events.paused(logScreen);
    events.resumed(logScreen);

    events.roundIntro([&] { print(std::format("round {} coming up ({}-{}, first to {})", match.round, p1.roundsWon, p2.roundsWon, match.roundsToWin)); });
    events.roundStart([&] {
        print(std::format("round {}: fight! {} seconds; P1 {}/{} health, {}/{} beast; P2 {}/{} health, {}/{} beast", match.round, match.timer.seconds, p1.health,
                          p1.maxHealth, p1.beast, p1.maxBeast, p2.health, p2.maxHealth, p2.beast, p2.maxBeast));
    });
    events.roundEnd([&] {
        print(std::format("round {} over by {} with {} seconds left: P1 {} health, P2 {} health", match.round,
                          p1.knockedOut || p2.knockedOut ? "knock-out" : "time up", match.timer.seconds, p1.health, p2.health));
    });
    events.matchEnd([&] {
        if (match.winner)
            print(std::format("match over: player {} wins {}-{}", match.winner, match.player(match.winner).roundsWon, match.player(3 - match.winner).roundsWon));
        else
            print(std::format("match over ({}-{})", p1.roundsWon, p2.roundsWon));
    });
    events.matchLeft([] { print("left the fight"); });

    /* The game's own phase numbers, finer than the events. */
    events.everyFrame([] {
        const int phase = match.running ? match.phase : -1;
        if (phase != lastPhase && logPhases && phase >= 0)
            print(std::format("frame {}: phase {} ({}), timer {}", game.frames, phase, stateName(match.state), match.timer.frames));
        lastPhase = phase;
    });

    events.draw([&] {
        if (!showPanel || !match.running)
            return;
        const float width = 700, height = 84;
        const float x = (draw.width - width) / 2, y = draw.height - height - 12;
        const Color blue{120, 200, 255};
        draw.box(x, y, width, height, Color{0, 0, 0, 170});
        draw.outline(x, y, width, height, blue);
        draw.text(x + 8, y + 6, std::format("Round {} of first-to-{}   {}   {} s   (phase {})", match.round, match.roundsToWin, stateName(match.state), match.timer.seconds, match.phase), blue);
        drawFighter(p1, x + 8, y + 26);
        drawFighter(p2, x + 8 + width / 2, y + 26);
    });

    events.settings([] {
        ui.checkbox("Show the fight panel", showPanel);
        ui.checkbox("Log the game's phase numbers", logPhases);
    });

    print("watching fights");
}
