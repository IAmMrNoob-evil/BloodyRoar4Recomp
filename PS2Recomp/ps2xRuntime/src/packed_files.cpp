#include "packed_files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace packed_files
{
    namespace
    {
        namespace fs = std::filesystem;

        struct File
        {
            fs::path name;
            std::string_view bytes;
        };

        std::string_view resource(int number)
        {
            const HRSRC found = FindResourceW(nullptr, MAKEINTRESOURCEW(number), MAKEINTRESOURCEW(256));
            const HGLOBAL loaded = found ? LoadResource(nullptr, found) : nullptr;
            const void *const bytes = loaded ? LockResource(loaded) : nullptr;
            return bytes ? std::string_view(static_cast<const char *>(bytes), SizeofResource(nullptr, found)) : std::string_view();
        }

        // Read in full each time: a file that broke or was swapped is written again.
        bool same(const fs::path &path, std::string_view bytes)
        {
            const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return false;
            LARGE_INTEGER size{};
            bool equal = GetFileSizeEx(file, &size) && static_cast<size_t>(size.QuadPart) == bytes.size();
            std::vector<char> part(1u << 20);
            for (size_t at = 0; equal && at < bytes.size();)
            {
                DWORD got = 0;
                equal = ReadFile(file, part.data(), static_cast<DWORD>(part.size()), &got, nullptr) && got != 0 &&
                        got <= bytes.size() - at && std::memcmp(part.data(), bytes.data() + at, got) == 0;
                at += got;
            }
            CloseHandle(file);
            return equal;
        }

        bool write(const fs::path &path, std::string_view bytes)
        {
            std::error_code error;
            fs::create_directories(path.parent_path(), error);
            // Under another name first, so that a file is never there half.
            fs::path half = path;
            half += L"." + std::to_wstring(GetCurrentProcessId());
            const HANDLE file = CreateFileW(half.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return false;
            DWORD written = 0;
            const bool whole = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) && written == bytes.size();
            CloseHandle(file);
            if (whole && MoveFileExW(half.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
                return true;
            DeleteFileW(half.c_str());
            return false;
        }

        bool unpackTo(const fs::path &folder, const std::vector<File> &files)
        {
            for (const File &file : files)
                if (!same(folder / file.name, file.bytes) && !write(folder / file.name, file.bytes))
                    return false;
            return true;
        }
    }

    bool unpack()
    {
        std::vector<File> files;
        std::istringstream list{std::string(resource(999))};
        int number = 0;
        for (std::string name; list >> number && std::getline(list >> std::ws, name);)
        {
            if (!name.empty() && name.back() == '\r')
                name.pop_back();
            files.push_back({fs::path(name), resource(number)});
            if (files.back().bytes.empty())
            {
                std::fprintf(stderr, "[packed] %s is missing in the exe\n", name.c_str());
                return false;
            }
        }

        std::wstring exe(32768, L'\0');
        exe.resize(GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size())));
        std::error_code error;
        fs::path folder = fs::path(exe).parent_path() / "gs_cache" / "packed";
        if (!unpackTo(folder, files))
        {
            folder = fs::temp_directory_path(error) / "ps2EntryRunner";
            if (error || !unpackTo(folder, files))
            {
                std::fprintf(stderr, "[packed] cannot write the game's DLLs, neither next to the exe nor to the temporary folder\n");
                return false;
            }
        }
        // For PCSX2's renderers (gsb_bridge.cpp).
        _wputenv_s(L"PS2X_GS_RESOURCES", (folder / "resources").c_str());
        return SetDllDirectoryW(folder.c_str()) != 0;
    }
}
