/* Session recorder: keeps what is needed to look into (and replay) a played session afterwards, in
 * sessions/<start time>/ in the folder the game was started from:
 *   log.txt     everything the game logged
 *   inputs.txt  player 1's buttons (replay with PS2X_INPUT_SCRIPT)
 *   card/mc0    the memory card as it was at the start (for PS2X_MEMCARD_DIR)
 * The newest ten sessions stay. Switch it off in F2 > Mods.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

constexpr size_t Kept = 10;
static std::string folderName;

/* Paths can have letters of every language in them, so they go in and out as UTF-8. */
static std::string utf8(const fs::path &path)
{
    const auto text = path.u8string();
    return std::string(reinterpret_cast<const char *>(text.data()), text.size());
}
static fs::path fromUtf8(const std::string &text) { return fs::path(std::u8string(text.begin(), text.end())); }

/* Only folders this mod made: a time stamp for a name and a log.txt inside. */
static void removeOld(const fs::path &root)
{
    std::error_code error;
    std::vector<fs::path> sessions;
    for (const auto &entry : fs::directory_iterator(root, error))
    {
        const std::string name = utf8(entry.path().filename());
        if (name.size() == 19 && name[4] == '-' && name[7] == '-' && name[10] == '_' && fs::exists(entry.path() / "log.txt", error))
            sessions.push_back(entry.path());
    }
    std::sort(sessions.begin(), sessions.end());
    for (size_t i = 0; i + Kept < sessions.size(); ++i)
        fs::remove_all(sessions[i], error);
}

void start()
{
    if (std::getenv("PS2X_INPUT_SCRIPT"))
    {
        print("a scripted run: not recording");
        return;
    }

    std::error_code error;
    const fs::path root = fs::absolute("sessions", error);
    char stamp[32]{};
    const std::time_t now = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", std::localtime(&now));
    const fs::path folder = root / stamp;
    folderName = utf8(folder);

    fs::create_directories(folder / "card", error);
    if (error || !record.log(utf8(folder / "log.txt")))
    {
        print("cannot write to ", folderName);
        return;
    }
    record.buttons(utf8(folder / "inputs.txt"));
    fs::copy(fromUtf8(global.memoryCardFolder), folder / "card" / "mc0", fs::copy_options::recursive, error);
    if (error)
        print("could not copy the memory card: ", error.message());
    removeOld(root);

    events.settings([] {
        ui.text("Recording this session to:");
        ui.text(folderName);
    });
    print("recording to ", folderName);
}
