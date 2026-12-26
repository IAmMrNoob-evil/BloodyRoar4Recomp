/* Example mod: rearranges Bloody Roar 4's fight HUD. Its settings in F2 > Mods move, resize or hide each piece (the
 * timer, both fighters' bars, names, round markers and hit counters and the round call); the layout is kept in
 * layout.ini in its folder and used again in later games.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <fstream>

struct Piece
{
    std::string key;   /* in layout.ini */
    std::string title; /* in the menu */
    HudPart part;
    float across = 0, down = 0, size = 1;
    bool shown = true;

    void apply() const
    {
        part.move(across, down).size(size);
        if (shown)
            part.show();
        else
            part.hide();
    }
};

static Piece pieces[] = {
    {"timer", "Timer", hud.timer},
    {"p1_bars", "Player 1 bars", hud.player1.bars},
    {"p2_bars", "Player 2 bars", hud.player2.bars},
    {"p1_name", "Player 1 name", hud.player1.name},
    {"p2_name", "Player 2 name", hud.player2.name},
    {"p1_rounds", "Player 1 round markers", hud.player1.rounds},
    {"p2_rounds", "Player 2 round markers", hud.player2.rounds},
    {"p1_hits", "Player 1 hit counter", hud.player1.hits},
    {"p2_hits", "Player 2 hit counter", hud.player2.hits},
    {"round_call", "Round call (FIGHT, K.O.)", hud.roundCall},
};

/* layout.ini: one line per piece, "key across down size shown", e.g. "timer 0 380 1.5 1". */
static void load()
{
    std::ifstream file(global.modFolder + "layout.ini");
    std::string line, key;
    while (std::getline(file, line))
    {
        std::istringstream words(line);
        float across, down, size;
        int shown;
        if (words >> key >> across >> down >> size >> shown)
            for (Piece &piece : pieces)
                if (piece.key == key)
                    piece.across = across, piece.down = down, piece.size = size, piece.shown = shown != 0;
    }
}

static void save()
{
    std::ofstream file(global.modFolder + "layout.ini");
    file << "# piece, move right, move down (in the game's 640x448 picture), size, shown\n";
    for (const Piece &piece : pieces)
        file << piece.key << " " << piece.across << " " << piece.down << " " << piece.size << " " << piece.shown << "\n";
    if (!file)
        print("could not save layout.ini");
}

void start()
{
    load();
    for (const Piece &piece : pieces)
        piece.apply();

    events.settings([] {
        bool anyChanged = false;
        for (Piece &piece : pieces)
        {
            const std::string id = "##" + piece.key; /* the labels are the same for each piece; this keeps them apart */
            int across = static_cast<int>(piece.across), down = static_cast<int>(piece.down); /* whole pixels */
            bool changed = ui.checkbox(piece.title + id, piece.shown);
            if (ui.slider("across" + id, across, -640, 640))
                piece.across = static_cast<float>(across), changed = true;
            if (ui.slider("down" + id, down, -448, 448))
                piece.down = static_cast<float>(down), changed = true;
            if (ui.slider("size" + id, piece.size, 0.25f, 3.0f))
                changed = true;
            if (ui.button("Reset" + id))
                piece.across = piece.down = 0, piece.size = 1, piece.shown = true, changed = true;
            if (changed)
                piece.apply(), anyChanged = true;
        }
        if (anyChanged)
            save();
    });
}
