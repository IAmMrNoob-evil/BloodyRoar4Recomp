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
}

#endif
