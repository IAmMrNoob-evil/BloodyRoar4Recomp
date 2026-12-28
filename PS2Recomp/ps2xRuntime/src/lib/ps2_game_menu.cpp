#include "ps2_game_menu.h"

#if defined(PS2X_ENABLE_DEBUG_UI) && !defined(PLATFORM_VITA)
#include "ps2_runtime.h"
#include "runtime/ps2_gamepad.h"
#include "runtime/ps2_input_config.h"
#include "runtime/ps2_log_capture.h"
#include "runtime/ps2_speed.h"
#include "runtime/ps2_picture.h"
#include "runtime/ps2_input_script.h"
#include "runtime/ps2_window.h"
#include "runtime/gs/gs_vulkan.h"
#include "runtime/ps2_vu_thread.h"
#include "modding_framework/ps2_mods.h"
#include "modding_framework/ps2x_mod_api.h"
#include "antialiasing/ps2_antialiasing.h"
#include "imgui.h"
#include "raylib.h"
#include "rlImGui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace
{
    // The drawing functions mods get (ps2x_mod_api.h, version 4), on ImGui.
    namespace mod_draw
    {
        void pushId(const char *id) { ImGui::PushID(id); }
        void popId() { ImGui::PopID(); }
        void screenSize(float *width, float *height)
        {
            const ImVec2 size = ImGui::GetIO().DisplaySize;
            *width = size.x;
            *height = size.y;
        }
        // Over the game's picture and under the menus.
        void rect(float x, float y, float w, float h, uint32_t color, float thickness)
        {
            ImDrawList *list = ImGui::GetBackgroundDrawList();
            if (thickness <= 0.0f)
                list->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), color);
            else
                list->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), color, 0.0f, 0, thickness);
        }
        void line(float x1, float y1, float x2, float y2, uint32_t color, float thickness)
        {
            ImGui::GetBackgroundDrawList()->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), color, thickness > 0.0f ? thickness : 1.0f);
        }
        void text(float x, float y, uint32_t color, float size, const char *text)
        {
            ImGui::GetBackgroundDrawList()->AddText(ImGui::GetFont(), size > 0.0f ? size : ImGui::GetFontSize(), ImVec2(x, y), color, text);
        }
        int panelBegin(const char *title, float x, float y)
        {
            ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_FirstUseEver);
            return ImGui::Begin(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking |
                                                    ImGuiWindowFlags_NoFocusOnAppearing)
                       ? 1
                       : 0;
        }
        void panelEnd() { ImGui::End(); }
        void uiText(const char *text) { ImGui::TextUnformatted(text); }
        int uiButton(const char *label) { return ImGui::Button(label) ? 1 : 0; }
        int uiCheckbox(const char *label, int *value)
        {
            bool on = *value != 0;
            const bool changed = ImGui::Checkbox(label, &on);
            *value = on ? 1 : 0;
            return changed ? 1 : 0;
        }
        int uiSliderInt(const char *label, int *value, int min, int max) { return ImGui::SliderInt(label, value, min, max) ? 1 : 0; }
        int uiSliderFloat(const char *label, float *value, float min, float max) { return ImGui::SliderFloat(label, value, min, max) ? 1 : 0; }
        void uiSameLine() { ImGui::SameLine(); }
        int uiInputText(const char *label, char *buffer, uint32_t size) { return ImGui::InputText(label, buffer, size) ? 1 : 0; }

        int mouse(ps2x_mouse *out)
        {
            const ImGuiIO &io = ImGui::GetIO();
            if (io.WantCaptureMouse || !IsWindowFocused() || !ImGui::IsMousePosValid())
                return 0;
            *out = {io.MousePos.x, io.MousePos.y, io.MouseDelta.x, io.MouseDelta.y, io.MouseWheel,
                    (io.MouseDown[0] ? 1 : 0) | (io.MouseDown[1] ? 2 : 0) | (io.MouseDown[2] ? 4 : 0)};
            return 1;
        }

        int uiDropdown(const char *label, int *value, const char *const *names, int count) { return ImGui::Combo(label, value, names, count) ? 1 : 0; }

        int uiTabs(const char *id, int *value, const char *const *names, int count)
        {
            // ImGui keeps the open tab itself; when the mod sets another one, it has to be told.
            ImGuiStorage *const kept = ImGui::GetStateStorage();
            const ImGuiID key = ImGui::GetID(id);
            const bool set = kept->GetInt(key, -1) != *value;
            int open = *value;
            if (ImGui::BeginTabBar(id))
            {
                for (int i = 0; i < count; ++i)
                    if (ImGui::BeginTabItem(names[i], nullptr, set && i == *value ? ImGuiTabItemFlags_SetSelected : 0))
                    {
                        open = i;
                        ImGui::EndTabItem();
                    }
                ImGui::EndTabBar();
            }
            const bool changed = !set && open != *value;
            if (changed)
                *value = open;
            kept->SetInt(key, *value);
            return changed ? 1 : 0;
        }

        const ps2_mods::DrawApi kApi = {pushId, popId, screenSize, rect, line, text, panelBegin, panelEnd,
                                        uiText, uiButton, uiCheckbox, uiSliderInt, uiSliderFloat, uiSameLine, uiInputText, mouse, uiDropdown, uiTabs};
    }

    // Mods tab: what is in the mods folder, switches for each, and what the mods have logged.
    // True when a setting was changed that belongs in the settings file.
    bool drawMods()
    {
        const std::string folder = ps2_mods::folder();
        ImGui::TextWrapped("Mods are folders in %s", folder.c_str());
        if (ImGui::Button("Open the mods folder"))
        {
            std::error_code ec;
            std::filesystem::create_directories(std::filesystem::u8path(folder), ec);
            OpenURL(folder.c_str());
        }
        bool changed = false;
        static std::string s_refused; // a folder that was chosen but could not be used
        ImGui::SameLine();
        if (ImGui::Button("Change the folder..."))
        {
            if (const std::string wanted = ps2_mods::askForFolder(); !wanted.empty())
            {
                changed = ps2_mods::chooseFolder(wanted);
                s_refused = changed ? std::string() : wanted;
            }
        }
        if (!ps2_mods::chosenFolder().empty())
        {
            ImGui::SameLine();
            if (ImGui::Button("Use the normal folder"))
            {
                changed = ps2_mods::chooseFolder("");
                s_refused.clear();
            }
        }
        const ImVec4 warning(1.0f, 0.75f, 0.35f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, warning);
        const std::string problem = ps2_mods::folderProblem();
        if (!problem.empty())
            ImGui::TextWrapped("%s", problem.c_str());
        if (!s_refused.empty())
            ImGui::TextWrapped("Could not use %s", s_refused.c_str());
        if (const std::string next = ps2_mods::nextFolder(); next != folder && problem.rfind(next, 0) != 0)
            ImGui::TextWrapped("From the next start: %s. Move your mods there yourself.", next.c_str());
        ImGui::PopStyleColor();
        ImGui::TextDisabled("Switching a mod on or off takes effect at the next start.");
        bool hotSwap = ps2_mods::hotSwap();
        if (ImGui::Checkbox("Swap mods between fights", &hotSwap))
        {
            ps2_mods::setHotSwap(hotSwap);
            changed = true;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Mods that only change models, textures or moves need no restart.");
        ImGui::Separator();

        const auto mods = ps2_mods::list();
        if (mods.empty())
            ImGui::TextDisabled("No mods installed.");
        for (const auto &mod : mods)
        {
            ImGui::PushID(mod.folder.c_str());
            bool enabled = mod.enabled;
            if (ImGui::Checkbox("##on", &enabled))
                ps2_mods::setEnabled(mod.folder, enabled);
            ImGui::SameLine();
            ImGui::TextUnformatted(mod.name.c_str());
            if (!mod.version.empty())
            {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", mod.version.c_str());
            }
            if (!mod.author.empty())
            {
                ImGui::SameLine();
                ImGui::TextDisabled("by %s", mod.author.c_str());
            }
            ImGui::Indent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
            if (!mod.description.empty())
                ImGui::TextWrapped("%s", mod.description.c_str());
            if (mod.loaded)
                ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "%s", mod.status.c_str());
            else
                ImGui::TextDisabled("%s", mod.status.c_str());
            if (mod.loaded && ps2_mods::hasMenu(mod.folder) && ImGui::TreeNode("Settings"))
            {
                ps2_mods::drawMenu(mod.folder);
                ImGui::TreePop();
            }
            ImGui::Unindent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
            ImGui::PopID();
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Mod log");
        if (ImGui::BeginChild("mod-log", ImVec2(0, 0), ImGuiChildFlags_Borders))
        {
            for (const auto &line : ps2_mods::logLines())
                ImGui::TextUnformatted(line.c_str());
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndChild();
        return changed;
    }

    constexpr int kMenuKey = KEY_F2;
    constexpr int kDebuggerKey = KEY_F1;
    constexpr int kFullscreenKey = KEY_F11;

    bool readNumber(const std::string &text, int &value)
    {
        char *end = nullptr;
        const long number = std::strtol(text.c_str(), &end, 10);
        if (end == text.c_str())
            return false;
        value = static_cast<int>(std::clamp(number, 1l, static_cast<long>(ps2_speed::kMax)));
        return true;
    }

    // A switch with a number box next to it and a 50% to 200% slider (of 60) under both.
    // Returns true when the value is to be used, `done` when it is also to be saved.
    bool rateSetting(const char *label, const char *id, bool &on, int &value, int lowest, bool &done)
    {
        ImGui::PushID(id);
        bool changed = ImGui::Checkbox(label, &on);
        done = done || changed;
        ImGui::BeginDisabled(!on);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(60.0f);
        // Used once typing is finished: on the way to 120 the box says 1. An emptied box changes nothing.
        static ImGuiID s_typingIn = 0;
        static char s_typed[8] = "";
        const ImGuiID box = ImGui::GetID("##number");
        char text[8];
        std::snprintf(text, sizeof text, "%d", value);
        if (s_typingIn == box)
            std::memcpy(text, s_typed, sizeof text);
        ImGui::InputText("##number", text, sizeof text, ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
        if (ImGui::IsItemActive())
        {
            s_typingIn = box;
            std::memcpy(s_typed, text, sizeof text);
        }
        else if (s_typingIn == box)
        {
            s_typingIn = 0;
            if (readNumber(text, value))
            {
                value = std::max(value, lowest);
                changed = done = true;
            }
        }
        ImGui::SetNextItemWidth(260.0f);
        int percent = (value * 100 + ps2_speed::kNormal / 2) / ps2_speed::kNormal;
        if (ImGui::SliderInt("##percent", &percent, 50, 200, "%d%%", ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp))
        {
            value = (percent * ps2_speed::kNormal + 50) / 100;
            changed = true;
        }
        done = done || ImGui::IsItemDeactivatedAfterEdit();
        ImGui::EndDisabled();
        ImGui::PopID();
        return changed;
    }

    // Each picture waits for the screen's next refresh, so that none is swapped in halfway down the screen.
    // The game itself does not wait. raylib remembers whether it is on.
    bool vsync() { return IsWindowState(FLAG_VSYNC_HINT); }
    void setVsync(bool on)
    {
        if (on)
            SetWindowState(FLAG_VSYNC_HINT);
        else
            ClearWindowState(FLAG_VSYNC_HINT);
    }

    struct Renderer
    {
        const char *id;
        const char *label;
        bool inMenu = true;
    };
    constexpr Renderer kRenderers[] = {
        // PS2Recomp's own renderer is not offered in the menu; to have it there, take out the "false". It still works
        // with renderer=software in ps2x_settings.ini, and draws when the chosen renderer cannot start.
        // Note: it hasn't really been improved upon, so expect worse performance than with the others.
        {"software", "PS2Recomp software", false},
        {"vulkan", "Vulkan (PCSX2)"},
        {"dx11", "Direct3D 11 (PCSX2)"},
        {"dx12", "Direct3D 12 (PCSX2)"},
        {"pcsx2_software", "Software (PCSX2)"},
    }; // same order as ps2x_vk::kCpu, kVulkan, kD3D11, kD3D12, kSoftware

    PS2Runtime *s_runtime = nullptr; // the running game, for switching renderers from the menu
    bool s_rendererShown = false;
    bool s_toSettings = false; // a test run opened the menu: show the Settings tab
}

void PS2GameMenu::initialize()
{
    // raylib closes the window on Esc by default, but Esc is a game button here.
    SetExitKey(KEY_NULL);
    const char *path = std::getenv("PS2X_SETTINGS");
    m_path = (path && *path) ? std::string(path) : std::string(GetApplicationDirectory()) + "ps2x_settings.ini";
    ps2InputConfig(1).setEnabled(false); // player 2 starts switched off; the settings file or the menu switches them on
    ps2_vu_thread::setEnabled(true); // the game's default; the settings file may switch it off
    ps2_mods::setDrawApi(&mod_draw::kApi);
    load();
    if (!std::getenv("PS2X_WINDOW_MINIMIZED"))
        ps2_window::g_keptSize = ps2_window::restore();
}

// Saves where the window is once it has stayed there for a second, or right away.
void PS2GameMenu::keepWindowPlace(bool now)
{
    // A scripted test run leaves the settings file as it is.
    static const bool scripted = std::getenv("PS2X_INPUT_SCRIPT") || std::getenv("PS2X_WINDOW_MINIMIZED");
    static ps2_window::Place saved = ps2_window::place(), last = saved;
    static double changedAt = 0.0;
    ps2_window::follow(now);
    const ps2_window::Place &place = ps2_window::place();
    if (place != last)
        last = place, changedAt = GetTime();
    if (scripted || place == saved || (!now && GetTime() - changedAt < 1.0))
        return;
    saved = place;
    save();
}

void PS2GameMenu::shutdown() { keepWindowPlace(true); }

void PS2GameMenu::load()
{
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t equals = line.find('=');
        if (equals == std::string::npos || line[0] == '#')
            continue;
        if (!readSetting(line.substr(0, equals), line.substr(equals + 1)))
            std::cerr << "[settings] ignored line: " << line << std::endl;
    }
    applySpeed();
}

bool PS2GameMenu::readSetting(const std::string &name, const std::string &value)
{
    {
        if (name == "show_speed")
            m_showSpeed = value != "0";
        else if (name == "show_vps")
            m_showVps = value != "0";
        else if (name == "focus_only")
            m_focusOnly = value != "0";
        else if (name == "vsync")
            setVsync(value != "0");
        else if (name == "message_window")
            ps2_log_capture::showMessageWindow(value != "0");
        else if (name == "save_messages")
            ps2_log_capture::saveMessages(value != "0");
        else if (name == "window_place")
            return ps2_window::read(value, ps2_window::place());
        else if (name == "p1_enabled")
            ps2InputConfig(0).setEnabled(value != "0");
        else if (name == "p2_enabled")
            ps2InputConfig(1).setEnabled(value != "0");
        else if (name == "vps_unlocked")
            m_vpsUnlocked = value != "0";
        else if (name == "vps")
        {
            if (readNumber(value, m_vps))
                m_vps = std::max(m_vps, ps2_speed::kMinVps);
        }
        else if (name == "fps_limited" || name == "fps_limit")
            return true; // from before that setting was taken out
        else if (name == "mod_hot_swap")
            ps2_mods::setHotSwap(value != "0");
        else if (name == "mods_folder")
            ps2_mods::setChosenFolder(value);
        else if (name == "vu1_thread")
            ps2_vu_thread::setEnabled(value != "0");
        else if (name == "resolution")
            ps2_picture::setResolution(std::atoi(value.c_str()));
        else if (name == "widescreen")
            ps2_picture::setWidescreen(value != "0");
        else if (name == "antialiasing")
            ps2_antialiasing::choose(value);
        else if (name.rfind("antialiasing.", 0) == 0) // antialiasing.METHOD.SETTING
        {
            for (ps2_antialiasing::Method &method : ps2_antialiasing::methods())
                for (ps2_antialiasing::Setting &setting : method.settings)
                    if (name == "antialiasing." + method.id + "." + setting.name)
                        setting.value = std::clamp(std::strtof(value.c_str(), nullptr), setting.least, std::max(setting.least, setting.most));
        }
        else if (name == "renderer")
        {
            for (int i = 0; i < IM_ARRAYSIZE(kRenderers); ++i)
                if (value == kRenderers[i].id)
                    m_renderer = i;
        }
        else
            return name.rfind("p2.", 0) == 0 ? ps2InputConfig(1).readEntry(name.substr(3), value) : ps2InputConfig(0).readEntry(name, value);
    }
    return true;
}

void PS2GameMenu::applySpeed()
{
    ps2_speed::setVps(m_vpsUnlocked ? m_vps : ps2_speed::kNormal);
}

void PS2GameMenu::save()
{
    std::ofstream out(m_path, std::ios::trunc);
    out << "# PS2 button = key 1, key 2, controller button (raylib codes, 0 = not set); p2. lines are player 2's\n";
    ps2InputConfig(0).write(out);
    ps2InputConfig(1).write(out, "p2.");
    out << "show_speed=" << (m_showSpeed ? 1 : 0) << '\n'
        << "show_vps=" << (m_showVps ? 1 : 0) << '\n'
        << "focus_only=" << (m_focusOnly ? 1 : 0) << '\n'
        << "vsync=" << (vsync() ? 1 : 0) << '\n'
        << "message_window=" << (ps2_log_capture::messageWindowShown() ? 1 : 0) << '\n'
        << "save_messages=" << (ps2_log_capture::savesMessages() ? 1 : 0) << '\n'
        << "window_place=" << ps2_window::write(ps2_window::place()) << '\n'
        << "p1_enabled=" << (ps2InputConfig(0).enabled() ? 1 : 0) << '\n'
        << "p2_enabled=" << (ps2InputConfig(1).enabled() ? 1 : 0) << '\n'
        << "vps_unlocked=" << (m_vpsUnlocked ? 1 : 0) << '\n'
        << "vps=" << m_vps << '\n'
        << "renderer=" << kRenderers[m_renderer].id << '\n'
        << "mod_hot_swap=" << (ps2_mods::hotSwap() ? 1 : 0) << '\n'
        << "mods_folder=" << ps2_mods::chosenFolder() << '\n'
        << "vu1_thread=" << (ps2_vu_thread::enabled() ? 1 : 0) << '\n'
        << "resolution=" << ps2_picture::resolution() << '\n'
        << "widescreen=" << (ps2_picture::widescreen() ? 1 : 0) << '\n'
        << "antialiasing=" << ps2_antialiasing::chosen() << '\n';
    for (const ps2_antialiasing::Method &method : ps2_antialiasing::methods())
        for (const ps2_antialiasing::Setting &setting : method.settings)
            out << "antialiasing." << method.id << '.' << setting.name << '=' << setting.value << '\n';
    out.close();
    if (!out)
        m_message = "Could not save to " + m_path;
}

void PS2GameMenu::beginFrame()
{
    rlImGuiBegin();
}

void PS2GameMenu::endFrame()
{
    rlImGuiEnd();
}

void PS2GameMenu::measureSpeed(PS2Runtime &runtime)
{
    const double now = GetTime();
    const uint64_t tick = runtime.eeScheduler().currentVSyncTick();
    const uint64_t frames = runtime.eeScheduler().shownFrameCount();
    if (m_speedSince < 0.0 || tick < m_speedTick || frames < m_speedFrames)
    {
        m_speedSince = now;
        m_speedTick = tick;
        m_speedFrames = frames;
    }
    else if (now - m_speedSince >= 1.0)
    {
        m_framesPerSecond = static_cast<double>(tick - m_speedTick) / (now - m_speedSince);
        m_shownPerSecond = static_cast<double>(frames - m_speedFrames) / (now - m_speedSince);
        m_speedSince = now;
        m_speedTick = tick;
        m_speedFrames = frames;
    }
}

void PS2GameMenu::drawSpeed()
{
    const ImGuiViewport *view = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x - 6.0f, view->WorkPos.y + view->WorkSize.y - 6.0f),
                            ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.6f);
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                                       ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoDocking;
    if (ImGui::Begin("##speed", nullptr, flags))
    {
        const double percent = m_framesPerSecond / ps2_speed::vps() * 100.0; // of the chosen speed
        const ImVec4 color = percent >= 95.0   ? ImVec4(0.45f, 1.0f, 0.45f, 1.0f)
                             : percent >= 50.0 ? ImVec4(1.0f, 0.85f, 0.3f, 1.0f)
                                               : ImVec4(1.0f, 0.45f, 0.4f, 1.0f);
        if (m_showSpeed)
            ImGui::TextColored(color, "FPS %.0f", m_shownPerSecond);
        if (m_showSpeed && m_showVps)
            ImGui::SameLine();
        if (m_showVps)
            ImGui::TextColored(color, "VPS %.0f", m_framesPerSecond);
    }
    ImGui::End();
}

void PS2GameMenu::drawControls()
{
    const bool capturingNow = m_captureButton >= 0;
    ImGui::BeginDisabled(capturingNow);
    for (int player = 0; player < ps2_gamepad::kPlayers; ++player)
    {
        if (player != 0)
            ImGui::SameLine();
        const std::string label = "Player " + std::to_string(player + 1);
        if (ImGui::RadioButton(label.c_str(), m_player == player))
        {
            m_player = player;
            m_message.clear();
        }
    }
    ImGui::EndDisabled();

    // On or off for a whole player: keyboard and controller.
    for (int player = 0; player < ps2_gamepad::kPlayers; ++player)
    {
        if (player != 0)
            ImGui::SameLine();
        bool on = ps2InputConfig(player).enabled();
        if (ImGui::Checkbox(("Player " + std::to_string(player + 1) + " controls on").c_str(), &on))
        {
            ps2InputConfig(player).setEnabled(on);
            save();
        }
    }
    if (!ps2InputConfig(m_player).enabled())
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "Off: player %d's keys and controller do nothing in the game.", m_player + 1);

    PS2InputConfig &input = ps2InputConfig(m_player);
    const std::string pad = ps2_gamepad::name(m_player);
    ImGui::TextWrapped("Click a box, then press the new key or button. Right-click a box to clear it.");
    ImGui::TextDisabled("Controller: %s", pad.empty() ? (m_player == 0 ? "none connected" : "none (connect a second one)")
                                                      : pad.c_str());
    if (ImGui::Button("Reset to defaults"))
    {
        input.resetToDefaults();
        // Player 1's default keys may have been given to player 2.
        if (m_player == 0)
            for (size_t b = 0; b < PS2InputConfig::kButtonCount; ++b)
                for (auto slot : {PS2InputConfig::Key1, PS2InputConfig::Key2})
                    ps2InputConfig(1).removeKey(input.get(b, slot));
        m_message = "Buttons are back to the defaults.";
        save();
    }
    ImGui::SameLine();
    if (ImGui::Button("Swap controllers"))
    {
        ps2_gamepad::swapPlayers();
        m_message = "Player 1 and player 2 swapped controllers.";
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(m_message.c_str());

    // Keys pressed while waiting must not also work the menu.
    const bool capturing = m_captureButton >= 0;
    constexpr ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY |
                                      ImGuiTableFlags_SizingStretchSame;
    if (ImGui::BeginTable("bindings", 4, flags))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("PS2 button");
        ImGui::TableSetupColumn("Key");
        ImGui::TableSetupColumn("Second key");
        ImGui::TableSetupColumn("Controller");
        ImGui::TableHeadersRow();
        ImGui::BeginDisabled(capturing);
        for (int b = 0; b < static_cast<int>(PS2InputConfig::kButtonCount); ++b)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(PS2InputConfig::buttons()[b].label);
            for (int s = 0; s < PS2InputConfig::kSlotCount; ++s)
            {
                ImGui::TableNextColumn();
                const auto slot = static_cast<PS2InputConfig::Slot>(s);
                const int code = input.get(b, slot);
                std::string text = slot == PS2InputConfig::Gamepad ? ps2_gamepad::buttonName(code, m_player)
                                                                   : PS2InputConfig::keyName(code);
                if (m_captureButton == b && m_captureSlot == s)
                    text = "Press...";
                text += "##" + std::to_string(b * PS2InputConfig::kSlotCount + s);
                if (ImGui::Button(text.c_str(), ImVec2(-1.0f, 0.0f)))
                {
                    m_captureButton = b;
                    m_captureSlot = s;
                    m_message = "Press Esc to cancel.";
                }
                if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                {
                    input.clear(b, slot);
                    m_message.clear();
                    save();
                }
            }
        }
        ImGui::EndDisabled();
        ImGui::EndTable();
    }
    if (capturing)
        captureBinding();
}

void PS2GameMenu::captureBinding()
{
    if (IsKeyPressed(KEY_ESCAPE))
    {
        m_captureButton = -1;
        m_message.clear();
        return;
    }

    const auto slot = static_cast<PS2InputConfig::Slot>(m_captureSlot);
    int code = 0;
    if (slot == PS2InputConfig::Gamepad)
    {
        code = ps2InputConfig().away() ? 0 : ps2_gamepad::pressedNow(m_player);
    }
    else
    {
        for (int key = KEY_SPACE; key <= KEY_KB_MENU && code == 0; ++key)
            if (key != kMenuKey && key != kDebuggerKey && key != kFullscreenKey && IsKeyPressed(key))
                code = key;
    }
    if (code == 0)
        return;

    // A key works for one player only; controller buttons belong to each player's own controller.
    const int other = slot == PS2InputConfig::Gamepad ? -1 : ps2InputConfig(1 - m_player).removeKey(code);
    const int previous = ps2InputConfig(m_player).assign(m_captureButton, slot, code);
    m_message = other >= 0      ? "Taken from player " + std::to_string(2 - m_player) + "'s " + PS2InputConfig::buttons()[other].label + "."
                : previous >= 0 ? std::string("Taken from ") + PS2InputConfig::buttons()[previous].label + "."
                                : "Saved.";
    m_captureButton = -1;
    save();
}

void PS2GameMenu::drawPicture()
{
    using namespace ps2_picture;
    const bool card = m_renderer != ps2x_vk::kCpu && m_renderer != ps2x_vk::kSoftware;
    bool byMethod = false; // FSR's slider says how big instead
    for (const ps2_antialiasing::Method &method : ps2_antialiasing::methods())
        byMethod = byMethod || (method.id == ps2_antialiasing::chosen() && method.quality >= 0);
    const auto name = [](int times) {
        char text[48];
        std::snprintf(text, sizeof text, "%dx (%d x %d)%s", times, kWidth * times, kHeight * times, times == 1 ? ", like the PS2" : "");
        return std::string(text);
    };
    ImGui::BeginDisabled(!card || byMethod);
    if (ImGui::BeginCombo("Resolution", name(resolution()).c_str()))
    {
        for (int times = 1; times <= kMost; ++times)
            if (ImGui::Selectable(name(times).c_str(), times == resolution()))
            {
                setResolution(times);
                save();
            }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (!card)
        ImGui::TextDisabled("Software renderers always draw 1x. Vulkan and Direct3D can draw bigger.");
    else if (byMethod)
        ImGui::TextDisabled("The quality slider below picks it, to fit the window.");
    bool wide = widescreen();
    if (ImGui::Checkbox("Widescreen (16:9)", &wide))
    {
        setWidescreen(wide);
        save();
    }
    ImGui::TextDisabled("Shows more on the left and right. Health bars and menus get wider too.");
}

void PS2GameMenu::drawAntialiasing()
{
    ps2_antialiasing::Method *now = nullptr;
    for (ps2_antialiasing::Method &method : ps2_antialiasing::methods())
        if (method.id == ps2_antialiasing::chosen())
            now = &method;
    if (ImGui::BeginCombo("Anti-aliasing", now ? now->name.c_str() : "Off"))
    {
        if (ImGui::Selectable("Off", ps2_antialiasing::chosen().empty()))
        {
            ps2_antialiasing::choose("");
            save();
        }
        for (const ps2_antialiasing::Method &method : ps2_antialiasing::methods())
            if (ImGui::Selectable((method.name + "##" + method.id).c_str(), method.id == ps2_antialiasing::chosen()))
            {
                ps2_antialiasing::choose(method.id);
                save();
            }
        ImGui::EndCombo();
        return;
    }
    if (!now)
        return;
    for (ps2_antialiasing::Setting &setting : now->settings)
    {
        const std::string label = setting.label + "##" + setting.name;
        if (now->times >= 0 && &setting == &now->settings[now->times])
        {
            // A few fixed amounts, like 2x, 4x and 8x: one button each.
            for (size_t i = 0; i < setting.steps.size(); ++i)
            {
                if (i != 0)
                    ImGui::SameLine();
                if (ImGui::RadioButton((setting.steps[i].first + "##" + setting.name).c_str(), std::lround(setting.value) == static_cast<long>(i)))
                {
                    setting.value = static_cast<float>(i);
                    save();
                }
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(setting.label.c_str());
            continue;
        }
        if (!setting.steps.empty())
        {
            int step = static_cast<int>(std::lround(setting.value));
            if (ImGui::SliderInt(label.c_str(), &step, 0, static_cast<int>(setting.steps.size()) - 1,
                                 setting.steps[static_cast<size_t>(step)].first.c_str(), ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp))
                setting.value = static_cast<float>(step);
        }
        else
            ImGui::SliderFloat(label.c_str(), &setting.value, setting.least, setting.most, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::IsItemDeactivatedAfterEdit())
            save();
    }
    if (!now->error.empty())
        ImGui::TextWrapped("Does not work: %s.", now->error.c_str());
    else if (!now->description.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", now->description.c_str());
        ImGui::PopStyleColor();
    }
}

// Switches at once; the PS2's video memory moves to the new renderer.
void PS2GameMenu::useRenderer(int renderer)
{
    std::string error;
    if (ps2x_vk::switchTo(s_runtime->gs(), &s_runtime->memory().gs(), renderer, &error))
    {
        m_renderer = renderer;
        m_message = std::string("Now drawing with ") + kRenderers[renderer].label + ".";
        save();
    }
    else
    {
        m_message = std::string(ps2x_vk::rendererName(renderer)) + " could not start: " + error;
        m_renderer = ps2x_vk::activeRenderer();
    }
}

void PS2GameMenu::drawSettings()
{
    if (ImGui::Checkbox("Show FPS", &m_showSpeed))
        save();
    ImGui::TextDisabled("Now: FPS %.0f (pictures shown per second)", m_shownPerSecond);
    if (ImGui::Checkbox("Show VPS", &m_showVps))
        save();
    ImGui::TextDisabled("Now: VPS %.0f (the game's speed: 60 is full speed)", m_framesPerSecond);
    ImGui::Spacing();
    bool saveNow = false;
    const bool speedChanged = rateSetting("Unlock VPS", "vps", m_vpsUnlocked, m_vps, ps2_speed::kMinVps, saveNow);
    ImGui::TextDisabled("Makes the whole game faster or slower, with its sound and FPS. Off: 60.");
    if (speedChanged)
        applySpeed();
    if (saveNow)
        save();
    ImGui::Spacing();
    if (ImGui::BeginCombo("Renderer", kRenderers[m_renderer].label))
    {
        for (int i = 0; i < IM_ARRAYSIZE(kRenderers); ++i)
        {
            if (kRenderers[i].inMenu && ImGui::Selectable(kRenderers[i].label, i == m_renderer) && i != m_renderer && s_runtime)
            {
                useRenderer(i);
            }
        }
        ImGui::EndCombo();
    }
    drawPicture();
    drawAntialiasing();
    ImGui::Spacing();
    bool vu1Thread = ps2_vu_thread::enabled();
    if (ImGui::Checkbox("Run VU1 on its own thread (faster)", &vu1Thread))
    {
        ps2_vu_thread::setEnabled(vu1Thread);
        save();
    }
    ImGui::TextDisabled("The PS2's 3D maths chip works next to the game instead of in turn with it.");
    ImGui::Spacing();
    static constexpr std::pair<int, const char *> kModes[] = {
        {ps2_window::Windowed, "Windowed"}, {ps2_window::WindowedFullscreen, "Windowed fullscreen"}};
    const int mode = ps2_window::mode();
    const char *modeName = "";
    for (const auto &[id, label] : kModes)
        if (id == mode)
            modeName = label;
    if (ImGui::BeginCombo("Window (F11)", modeName))
    {
        for (const auto &[id, label] : kModes)
            if (ImGui::Selectable(label, id == mode))
                ps2_window::setMode(id);
        ImGui::EndCombo();
    }
    static int s_size[2] = {};
    static bool s_typing = false; // keep what is being typed
    if (!s_typing)
        s_size[0] = GetScreenWidth(), s_size[1] = GetScreenHeight();
    ImGui::SetNextItemWidth(160.0f);
    ImGui::InputInt2("Window width and height", s_size);
    s_typing = ImGui::IsItemActive();
    if (ImGui::IsItemDeactivatedAfterEdit())
        ps2_window::resize(s_size[0], s_size[1]);
    bool waitForScreen = vsync();
    if (ImGui::Checkbox("VSync (no screen tearing)", &waitForScreen))
    {
        setVsync(waitForScreen);
        save();
    }
    ImGui::TextDisabled("Pictures show a little later. Smoothest with the screen at 60 Hz.");
    if (ImGui::Checkbox("Only take input while the window is focused", &m_focusOnly))
        save();
    ImGui::TextDisabled("Off: the controller also works while you are in another window.");
    ImGui::BeginDisabled(!ps2_log_capture::catchesMessages());
    bool messageWindow = ps2_log_capture::messageWindowShown();
    if (ImGui::Checkbox("Show message window", &messageWindow))
    {
        ps2_log_capture::showMessageWindow(messageWindow);
        save();
    }
    ImGui::TextDisabled("What the game reports, for finding problems.");
    bool saveMessages = ps2_log_capture::savesMessages();
    if (ImGui::Checkbox("Save messages to a file", &saveMessages))
    {
        ps2_log_capture::saveMessages(saveMessages);
        save();
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("ps2x_messages.txt next to the game's exe, a new one at every start.");
    if (!m_message.empty())
        ImGui::TextWrapped("%s", m_message.c_str());
    ImGui::Separator();
    if (ImGui::Button("Reset to default"))
        resetSettings();
    ImGui::SameLine();
    ImGui::TextDisabled("Everything on this page.");
}

void PS2GameMenu::resetSettings()
{
    m_showSpeed = true;
    m_showVps = false;
    m_vpsUnlocked = false;
    m_vps = ps2_speed::kNormal;
    m_focusOnly = true;
    setVsync(false);
    ps2_log_capture::showMessageWindow(false);
    ps2_log_capture::saveMessages(false);
    applySpeed();
    ps2_picture::setResolution(1);
    ps2_picture::setWidescreen(false);
    ps2_antialiasing::reset();
    ps2_vu_thread::setEnabled(true);
    ps2_window::resize(ps2_window::kWidth, ps2_window::kHeight);
    m_message = "The settings are back to the defaults.";
    if (s_runtime && m_renderer != ps2x_vk::kDefault)
        useRenderer(ps2x_vk::kDefault);
    save();
}

void PS2GameMenu::draw(PS2Runtime &runtime)
{
    s_runtime = &runtime;
    for (const std::string &setting : ps2_input_script::takeSettings()) // test runs only
    {
        const size_t equals = setting.find('=');
        const std::string name = setting.substr(0, equals), value = equals == std::string::npos ? "" : setting.substr(equals + 1);
        if (int width = 0, height = 0; name == "window" && std::sscanf(value.c_str(), "%dx%d", &width, &height) == 2)
            SetWindowSize(width, height);
        else if (name == "menu")
            m_visible = s_toSettings = value != "0";
        else if (!readSetting(name, value))
            std::cerr << "[input] no such setting: " << setting << std::endl;
        applySpeed();
    }
    if (!s_rendererShown)
    {
        // Show the renderer that actually started (a graphics-card one may have fallen back to the CPU).
        s_rendererShown = true;
        m_renderer = ps2x_vk::activeRenderer();
    }
    measureSpeed(runtime);
    ps2InputConfig().setAway(m_focusOnly && !IsWindowFocused());
    // Mods' overlays first, so the menu is drawn over them.
    ps2_mods::drawOverlays();

    if (IsKeyPressed(kFullscreenKey) && m_captureButton < 0)
        ps2_window::setMode(ps2_window::mode() == ps2_window::Windowed ? ps2_window::WindowedFullscreen : ps2_window::Windowed);
    keepWindowPlace(false);
    if (IsKeyPressed(kMenuKey))
        m_visible = !m_visible;
    const bool escapeCloses = m_captureButton < 0;
    if (m_visible)
    {
        const ImGuiViewport *view = ImGui::GetMainViewport();
        // In the middle when it opens, and again when the game's window got another size, so that it is never cut off.
        static ImVec2 s_room;
        const bool resized = s_room.x != view->WorkSize.x || s_room.y != view->WorkSize.y;
        s_room = view->WorkSize;
        const ImGuiCond when = resized ? ImGuiCond_Always : ImGuiCond_Appearing;
        ImGui::SetNextWindowPos(view->GetWorkCenter(), when, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::min(600.0f, view->WorkSize.x - 20.0f), std::min(520.0f, view->WorkSize.y - 20.0f)), when);
        if (ImGui::Begin("Menu (F2)", &m_visible, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings))
        {
            if (ImGui::BeginTabBar("menu-tabs"))
            {
                // A key is only waited for while its tab is showing.
                const bool controls = ImGui::BeginTabItem("Controls");
                if (controls)
                {
                    drawControls();
                    ImGui::EndTabItem();
                }
                else
                {
                    m_captureButton = -1;
                }
                if (ImGui::BeginTabItem("Settings", nullptr, s_toSettings ? ImGuiTabItemFlags_SetSelected : 0))
                {
                    s_toSettings = false;
                    drawSettings();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Mods"))
                {
                    if (drawMods())
                        save();
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
        if (escapeCloses && IsKeyPressed(KEY_ESCAPE))
            m_visible = false;
    }
    if (!m_visible)
    {
        m_captureButton = -1;
        m_message.clear();
    }
    // The Esc that closes the menu stays hidden from the game (it is Circle by default) until released.
    PS2InputConfig &input = ps2InputConfig();
    input.setBlocked(m_visible || (input.blocked() && IsKeyDown(KEY_ESCAPE)));

    if (m_showSpeed || m_showVps)
        drawSpeed();
}
#else
void PS2GameMenu::initialize() {}
void PS2GameMenu::beginFrame() {}
void PS2GameMenu::draw(PS2Runtime &) {}
void PS2GameMenu::endFrame() {}
#endif
