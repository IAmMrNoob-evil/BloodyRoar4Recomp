#ifndef PS2_GAME_MENU_H
#define PS2_GAME_MENU_H

#include <cstdint>
#include <string>

class PS2Runtime;

// The player's menu (F2): button mapping and settings. Separate from the debugger window (F1), but drawn
// in the same ImGui frame, which this class opens and closes because it also draws the speed display.
class PS2GameMenu
{
public:
    void initialize(); // after the window and ImGui exist; loads the settings file
    void beginFrame();
    void draw(PS2Runtime &runtime);
    void endFrame();
    void shutdown(); // while the window still exists

private:
    void keepWindowPlace(bool now);
    void load();
    void save();
    void drawControls();
    void drawSettings();
    void resetSettings(); // the Settings tab
    void useRenderer(int renderer);
    bool readSetting(const std::string &name, const std::string &value); // one line of the settings file
    void drawPicture();
    void drawAntialiasing();
    void applySpeed();
    void drawSpeed();
    void captureBinding();
    void measureSpeed(PS2Runtime &runtime);

    std::string m_path;
    std::string m_message;
    bool m_visible = false;
    bool m_showSpeed = true; // FPS
    bool m_showVps = false;
    bool m_focusOnly = true;    // keyboard and controllers only work while the window is in front
    bool m_vpsUnlocked = false; // the game runs at m_vps instead of 60
    int m_vps = 60;
    int m_renderer = 0;
    int m_captureButton = -1; // PS2 button waiting for a key, -1 for none
    int m_captureSlot = 0;
    int m_player = 0; // whose buttons the Controls tab shows
    double m_speedSince = -1.0;
    uint64_t m_speedTick = 0;
    double m_framesPerSecond = 0.0; // vblanks per second (VPS)
    uint64_t m_speedFrames = 0;
    double m_shownPerSecond = 0.0;  // pictures the game showed per second (FPS)
};

#endif
