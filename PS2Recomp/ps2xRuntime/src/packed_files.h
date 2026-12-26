#pragma once

// The DLLs and shader sources inside the exe (cmake/PackFiles.cmake).
namespace packed_files
{
    // Writes those that are missing or different to gs_cache/packed next to the exe (or to the temporary folder when
    // that is not allowed) and makes Windows look for DLLs there. First thing in main, before any of them is used.
    bool unpack();
}
