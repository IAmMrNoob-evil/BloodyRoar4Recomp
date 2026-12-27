#ifndef PS2_LOG_CAPTURE_H
#define PS2_LOG_CAPTURE_H

#include <filesystem>

// Lets a mod keep the game's whole log. install() copies everything written to std::cout and std::cerr
// from the start of the program; until a file is attached the first 4 MiB wait in memory.
namespace ps2_log_capture
{
    void install();
    // Writes what was logged so far to file, then everything after it as it is logged. False when not
    // installed or the file cannot be written.
    bool toFile(const std::filesystem::path &file);
    // Mods are loaded: nobody can ask for the log any more, so stop holding it.
    void dropWaiting();

    // Windows: the messages (stdout and stderr) are caught here, unless whoever started the game takes them (a pipe
    // or a file). The newest are kept in memory; from there they go to the message window and to ps2x_messages.txt
    // next to the exe, if those are on. The window is a process of its own, so closing it, or selecting text in it,
    // does nothing to the game.
    void catchMessages(); // first thing in main
    bool catchesMessages();
    void flushMessages(); // waits until everything written so far has got through
    bool messageWindowShown();
    void showMessageWindow(bool show);
    bool savesMessages();
    void saveMessages(bool save); // a new file each time it is switched on
    bool isMessageWindow(int argc, char *argv[]); // this process is to be that window
    int runMessageWindow();
    void showFailure(); // the game could not start: a box with the last messages
}

#endif
