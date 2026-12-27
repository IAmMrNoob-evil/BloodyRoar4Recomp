#include "runtime/ps2_log_capture.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <fcntl.h>
#include <io.h>
#endif

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <streambuf>
#include <string>
#include <thread>
#include <vector>

namespace ps2_log_capture
{
    namespace
    {
        struct Shared
        {
            std::mutex mutex;
            std::string waiting;
            bool holding = true;
            std::vector<std::filebuf *> files;
        };

        // Never destroyed: other threads may still write while the program ends.
        Shared *s_shared = nullptr;
        constexpr size_t kMaxWaiting = 4u * 1024u * 1024u;

        class TeeBuffer final : public std::streambuf
        {
        public:
            explicit TeeBuffer(std::streambuf *console) : m_console(console) {}

        protected:
            int overflow(int c) override
            {
                if (c != traits_type::eof())
                {
                    const char value = static_cast<char>(c);
                    xsputn(&value, 1);
                }
                return traits_type::not_eof(c);
            }

            std::streamsize xsputn(const char *text, std::streamsize size) override
            {
                std::lock_guard<std::mutex> lock(s_shared->mutex);
                m_console->sputn(text, size);
                for (std::filebuf *file : s_shared->files)
                    file->sputn(text, size);
                if (s_shared->holding && s_shared->waiting.size() < kMaxWaiting)
                    s_shared->waiting.append(text, static_cast<size_t>(size));
                return size;
            }

            int sync() override
            {
                std::lock_guard<std::mutex> lock(s_shared->mutex);
                m_console->pubsync();
                for (std::filebuf *file : s_shared->files)
                    file->pubsync();
                return 0;
            }

        private:
            std::streambuf *m_console;
        };
    }

    void install()
    {
        if (s_shared)
            return;
        s_shared = new Shared;
        std::cout.rdbuf(new TeeBuffer(std::cout.rdbuf()));
        std::cerr.rdbuf(new TeeBuffer(std::cerr.rdbuf()));
    }

    bool toFile(const std::filesystem::path &path)
    {
        if (!s_shared)
            return false;
        auto *file = new std::filebuf;
        if (!file->open(path, std::ios::out | std::ios::binary | std::ios::trunc))
        {
            delete file;
            return false;
        }
        std::lock_guard<std::mutex> lock(s_shared->mutex);
        file->sputn(s_shared->waiting.data(), static_cast<std::streamsize>(s_shared->waiting.size()));
        file->pubsync();
        s_shared->files.push_back(file);
        return true;
    }

    void dropWaiting()
    {
        if (!s_shared)
            return;
        std::lock_guard<std::mutex> lock(s_shared->mutex);
        s_shared->holding = false;
        std::string().swap(s_shared->waiting);
    }

    namespace
    {
        constexpr const char *kMessageWindow = "--message-window";
    }

    bool isMessageWindow(int argc, char *argv[])
    {
        return argc == 2 && std::strcmp(argv[1], kMessageWindow) == 0;
    }

#if defined(_WIN32)
    namespace
    {
        constexpr size_t kKept = 256u * 1024u;               // of the newest messages, in memory
        constexpr ULONGLONG kLargestFile = 20u * 1024u * 1024u;

        // Everything between the pipe that stdout and stderr write to and where the messages go.
        struct Messages
        {
            HANDLE written = nullptr;       // the pipe's reading end, for passOn only: a call from another thread would
                                            // wait until its ReadFile is done
            std::atomic<uint32_t> empty{0}; // how often passOn found nothing left in it
            std::mutex mutex;
            std::string kept;
            HANDLE window = nullptr; // the message window's process
            HANDLE toWindow = nullptr;
            HANDLE file = nullptr;
            ULONGLONG fileSize = 0;
        };
        Messages *s_messages = nullptr; // never destroyed: other threads may still write while the program ends

        std::wstring exePath()
        {
            std::wstring exe(32768, L'\0');
            exe.resize(GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size())));
            return exe;
        }

        std::filesystem::path filePath(const wchar_t *name)
        {
            return std::filesystem::path(exePath()).parent_path() / name;
        }

        bool isTaken(DWORD which)
        {
            const HANDLE handle = GetStdHandle(which);
            const DWORD type = handle && handle != INVALID_HANDLE_VALUE ? GetFileType(handle) : FILE_TYPE_UNKNOWN;
            return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
        }

        void close(HANDLE &handle)
        {
            if (handle)
                CloseHandle(handle);
            handle = nullptr;
        }

        bool writeAll(HANDLE to, const char *text, size_t size)
        {
            DWORD done = 0;
            return WriteFile(to, text, static_cast<DWORD>(size), &done, nullptr) && done == size;
        }

        // The functions below need the mutex.
        void openFile()
        {
            const HANDLE file = CreateFileW(filePath(L"ps2x_messages.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                            nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            s_messages->file = file == INVALID_HANDLE_VALUE ? nullptr : file;
            s_messages->fileSize = 0;
        }

        void toFileNow(const char *text, size_t size)
        {
            Messages &m = *s_messages;
            if (m.file && m.fileSize + size > kLargestFile)
            {
                // The full one is kept until the next is full too.
                close(m.file);
                MoveFileExW(filePath(L"ps2x_messages.txt").c_str(), filePath(L"ps2x_messages_older.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
                openFile();
            }
            if (m.file && writeAll(m.file, text, size))
                m.fileSize += size;
        }

        void passOn()
        {
            Messages &m = *s_messages;
            std::vector<char> text(64u * 1024u);
            DWORD got = 0;
            for (DWORD waiting = 0; PeekNamedPipe(m.written, nullptr, 0, nullptr, &waiting, nullptr);)
            {
                if (waiting == 0)
                {
                    ++m.empty;
                    Sleep(5);
                    continue;
                }
                if (!ReadFile(m.written, text.data(), static_cast<DWORD>(text.size()), &got, nullptr))
                    return;
                std::lock_guard<std::mutex> lock(m.mutex);
                m.kept.append(text.data(), got);
                if (m.kept.size() > kKept * 2u)
                    m.kept.erase(0, m.kept.size() - kKept);
                toFileNow(text.data(), got);
                if (m.toWindow && !writeAll(m.toWindow, text.data(), got))
                    close(m.toWindow); // it was closed
            }
        }
    }

    void catchMessages()
    {
        if (s_messages || isTaken(STD_OUTPUT_HANDLE) || isTaken(STD_ERROR_HANDLE))
            return;
#pragma warning(suppress : 4996)
        if (!_wfreopen(L"NUL", L"w", stdout) || !_wfreopen(L"NUL", L"w", stderr))
            return;
        HANDLE from = nullptr, to = nullptr;
        if (!CreatePipe(&from, &to, nullptr, 1024u * 1024u))
            return;
        const int pipe = _open_osfhandle(reinterpret_cast<intptr_t>(to), _O_TEXT);
        _dup2(pipe, _fileno(stdout));
        _dup2(pipe, _fileno(stderr));
        _close(pipe);
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        std::setvbuf(stderr, nullptr, _IONBF, 0);
        // For DLLs with a C library of their own.
        SetStdHandle(STD_OUTPUT_HANDLE, reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stdout))));
        SetStdHandle(STD_ERROR_HANDLE, reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stderr))));
        s_messages = new Messages;
        s_messages->written = from;
        std::thread(passOn).detach();
    }

    bool catchesMessages() { return s_messages != nullptr; }

    void flushMessages()
    {
        std::cout.flush();
        std::cerr.flush();
        if (!s_messages)
            return;
        // Twice: the first time it may have looked just before the last message came.
        const uint32_t before = s_messages->empty;
        for (int i = 0; i < 200 && s_messages->empty - before < 2u; ++i)
            Sleep(5);
    }

    bool messageWindowShown()
    {
        return s_messages && s_messages->window && WaitForSingleObject(s_messages->window, 0) == WAIT_TIMEOUT;
    }

    void showMessageWindow(bool show)
    {
        if (!s_messages || show == messageWindowShown())
            return;
        std::lock_guard<std::mutex> lock(s_messages->mutex);
        Messages &m = *s_messages;
        close(m.toWindow);
        if (m.window)
        {
            if (!show)
                TerminateProcess(m.window, 0);
            close(m.window);
        }
        if (!show)
            return;
        // Has room for all that is kept, so that the game never waits for the window to start.
        HANDLE from = nullptr;
        if (!CreatePipe(&from, &m.toWindow, nullptr, static_cast<DWORD>(kKept * 4u)))
            return;
        SetHandleInformation(from, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
        const std::wstring exe = exePath();
        std::wstring command = L"\"" + exe + L"\" " + std::wstring(kMessageWindow, kMessageWindow + std::strlen(kMessageWindow));
        STARTUPINFOW start{sizeof(start)};
        start.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        start.wShowWindow = SW_SHOWNOACTIVATE; // the game stays in front
        start.hStdInput = from;
        PROCESS_INFORMATION started{};
        const bool ok = CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &start, &started);
        const DWORD error = GetLastError();
        CloseHandle(from);
        if (!ok)
        {
            close(m.toWindow);
            std::fprintf(stderr, "[messages] the message window could not start: error %lu\n", error);
            return;
        }
        CloseHandle(started.hThread);
        m.window = started.hProcess;
        writeAll(m.toWindow, m.kept.data(), m.kept.size());
    }

    bool savesMessages() { return s_messages && s_messages->file; }

    void saveMessages(bool save)
    {
        if (!s_messages || save == savesMessages())
            return;
        std::lock_guard<std::mutex> lock(s_messages->mutex);
        close(s_messages->file);
        if (!save)
            return;
        openFile();
        toFileNow(s_messages->kept.data(), s_messages->kept.size());
    }

    int runMessageWindow()
    {
        const HANDLE game = GetStdHandle(STD_INPUT_HANDLE);
        if (!AllocConsole())
            return 1;
        SetConsoleTitleW(L"Game messages (closing this does not close the game)");
        SetConsoleOutputCP(CP_UTF8);
        const HANDLE console = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (console == INVALID_HANDLE_VALUE)
            return 1;
        // Selecting text stops everything that writes to a console, so what comes in then has to wait here, not in the game.
        static std::mutex mutex;
        static std::condition_variable more;
        static std::string waiting;
        std::thread([game] {
            std::vector<char> text(64u * 1024u);
            DWORD got = 0;
            while (ReadFile(game, text.data(), static_cast<DWORD>(text.size()), &got, nullptr))
            {
                std::lock_guard<std::mutex> lock(mutex);
                waiting.append(text.data(), got);
                if (waiting.size() > kKept * 4u)
                    waiting.erase(0, waiting.size() - kKept * 2u);
                more.notify_one();
            }
            ExitProcess(0); // the game has ended or closed this window
        }).detach();
        for (;;)
        {
            std::string text;
            {
                std::unique_lock<std::mutex> lock(mutex);
                more.wait(lock, [] { return !waiting.empty(); });
                text.swap(waiting);
            }
            for (size_t at = 0; at < text.size(); at += 4096u)
                writeAll(console, text.data() + at, std::min<size_t>(4096u, text.size() - at));
        }
    }

    void showFailure()
    {
        flushMessages();
        if (!s_messages)
            return;
        std::string last;
        {
            std::lock_guard<std::mutex> lock(s_messages->mutex);
            last = s_messages->kept;
        }
        size_t from = last.size();
        for (int lines = 0; from > 0 && last.size() - from < 1500u; --from)
            if (last[from - 1] == '\n' && from != last.size() && ++lines == 8)
                break;
        last.erase(0, from);
        MessageBoxA(nullptr, ("The game could not start or had to stop. Its last messages:\n\n" + last).c_str(), "PS2-Recomp", MB_OK | MB_ICONERROR);
    }
#else
    void catchMessages() {}
    bool catchesMessages() { return false; }
    void flushMessages() {}
    bool messageWindowShown() { return false; }
    void showMessageWindow(bool) {}
    bool savesMessages() { return false; }
    void saveMessages(bool) {}
    int runMessageWindow() { return 1; }
    void showFailure() {}
#endif
}
