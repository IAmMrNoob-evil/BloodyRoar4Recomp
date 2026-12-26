#include "runtime/ps2_log_capture.h"

#include <fstream>
#include <iostream>
#include <mutex>
#include <streambuf>
#include <string>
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
}
