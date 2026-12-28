#ifndef PS2_MODS_H
#define PS2_MODS_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Mod loader: finds mods in the "mods" folder next to the game (PS2X_MODS_DIR or the F2 menu can name another), loads
// the switched-on ones before the game starts and calls them back. The API mods see is ps2x_mod_api.h.
// Which mods are on is kept in mods/mods.ini ("folder=1" or "folder=0"); new mods start on.
class PS2Runtime;
struct R5900Context;

struct ps2x_mouse; // ps2x_mod_api.h

namespace ps2_mods
{
    struct Info
    {
        std::string folder; // folder name, the mod's id
        std::string name;
        std::string version;
        std::string author;
        std::string description;
        bool enabled = true; // as saved; takes effect at the next start
        bool loaded = false; // running now
        std::string status;  // why it is not running, or "running"
    };

    // Loads every switched-on mod and installs their hooks in the runtime's function table.
    // Called once, before the game thread starts.
    void loadAll(PS2Runtime &runtime, const std::string &gameId);
    // Runs the mods' vblank callbacks; game thread, start of each vblank.
    void onVBlank(uint64_t tick);
    // The game asks for a file on its disc ("fpack/chr/nag/0300.fpk"): what a mod has for it, or null.
    std::shared_ptr<const std::vector<uint8_t>> discFile(const std::string &name);
    // Hooked calls that were interrupted (the game switched threads inside them) and have not returned yet.
    extern uint32_t g_pendingReturns;
    // The EE scheduler calls this before resuming a thread while g_pendingReturns is not 0: runs the
    // after-hooks of a call that is returning now.
    void onResume(R5900Context *ctx);
    // Drawing into the game's picture (on_gs_draw). At each vblank (game thread) the mods draw; their
    // shapes wait until a renderer ends the frame, which then sends buildFramePacket's GIF packet (A+D
    // writes: set up, shapes, the game's registers put back) into the buffer it is about to show.
    void onFrameEnd();
    bool buildFramePacket(uint64_t pmode, uint64_t dispfb1, uint64_t dispfb2, std::vector<uint64_t> &packet);
    // Calls each mod's ps2x_mod_shutdown.
    void shutdownAll();

    // Drawing, filled in by the F2 menu (it owns ImGui); the mods' draw functions forward to it.
    struct DrawApi
    {
        void (*pushId)(const char *id);
        void (*popId)();
        void (*screenSize)(float *width, float *height);
        void (*rect)(float x, float y, float width, float height, uint32_t color, float thickness);
        void (*line)(float x1, float y1, float x2, float y2, uint32_t color, float thickness);
        void (*text)(float x, float y, uint32_t color, float size, const char *text);
        int (*panelBegin)(const char *title, float x, float y);
        void (*panelEnd)();
        void (*uiText)(const char *text);
        int (*uiButton)(const char *label);
        int (*uiCheckbox)(const char *label, int *value);
        int (*uiSliderInt)(const char *label, int *value, int min, int max);
        int (*uiSliderFloat)(const char *label, float *value, float min, float max);
        void (*uiSameLine)();
        int (*uiInputText)(const char *label, char *buffer, uint32_t size);
        int (*mouse)(ps2x_mouse *mouse); // 0: it is not over the picture
        int (*uiDropdown)(const char *label, int *value, const char *const *names, int count);
        int (*uiTabs)(const char *id, int *value, const char *const *names, int count);
    };
    void setDrawApi(const DrawApi *api);
    // Window thread, inside the ImGui frame: every running mod's overlay, or one mod's settings.
    void drawOverlays();
    bool hasMenu(const std::string &folder);
    void drawMenu(const std::string &folder);

    // For the F2 menu.
    std::string folder();        // where this run took its mods from
    std::string folderProblem(); // why that is not the chosen folder; empty when all is well
    std::string nextFolder();    // where the next start takes them from
    // The player's own mods folder, for the settings file; empty = the normal one.
    std::string chosenFolder();
    void setChosenFolder(const std::string &folder);
    // The same from the menu: makes the folder if needed. False when that does not work.
    bool chooseFolder(const std::string &folder);
    std::string askForFolder(); // Windows' own window for choosing a folder; empty = cancelled
    std::vector<Info> list();
    void setEnabled(const std::string &folder, bool enabled);
    // Whether a mod that only has a folder "files" (no .dll, costumes or stages) can be switched while the game
    // runs. The next loading of a fight then has it, or no longer has it.
    bool hotSwap();
    void setHotSwap(bool on);
    // Everything mods wrote with api->log, oldest first (the last few hundred lines).
    std::vector<std::string> logLines();
}

#endif
