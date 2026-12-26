cmake_minimum_required(VERSION 3.20)

project(PS2Runtime VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(PS2X_ENABLE_RUNNER_UNITY_BUILD "Build ps2EntryRunner with CMake unity build" ON)
set(PS2X_RUNNER_UNITY_BUILD_BATCH_SIZE 32 CACHE STRING "Unity build batch size for ps2EntryRunner")
option(PS2X_ENABLE_RUNNER_PCH "Precompile the heavy runtime headers for ps2EntryRunner" ON)
option(PS2X_ENABLE_SCCACHE "Use sccache as compiler launcher when available" ON)

option(PS2X_ENABLE_RUNTIME_LOGS "Enable PS2 runtime logs" ON)
option(PS2X_ENABLE_AGRESSIVE_LOGS "Enable very verbose/agressive PS2 runtime logs" ON)
option(PS2X_ENABLE_IOP_RPC_TRACE "Log unhandled IOP/SIF RPC trace suggestions" ON)
option(PS2X_STRICT_RETURN_DIAGNOSTICS "Route generated JR $ra returns through runtime branch diagnostics" OFF)
option(PS2X_SHOW_WINDOWS_CONSOLE "Show a console window for ps2EntryRunner on Windows release builds" ON)
option(PS2X_ENABLE_DEBUG_UI "Build the desktop runtime debug UI" ON)

if(PS2X_ENABLE_SCCACHE)
    find_program(PS2X_SCCACHE_PROGRAM sccache)

    if(PS2X_SCCACHE_PROGRAM)
        if(CMAKE_C_COMPILER)
            set(CMAKE_C_COMPILER_LAUNCHER "${PS2X_SCCACHE_PROGRAM}")
        endif()

        set(CMAKE_CXX_COMPILER_LAUNCHER "${PS2X_SCCACHE_PROGRAM}")
        message(STATUS "Using sccache: ${PS2X_SCCACHE_PROGRAM}")
    else()
        message(STATUS "sccache not found; continuing without compiler launcher")
    endif()
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ReleaseMode.cmake")

set(PS2X_IS_VITA OFF)

if((CMAKE_C_COMPILER MATCHES "arm-vita-eabi") OR
    (CMAKE_CXX_COMPILER MATCHES "arm-vita-eabi"))
    set(PS2X_IS_VITA ON)
endif()

set(PS2X_IS_ANDROID OFF)

if(ANDROID)
    set(PS2X_IS_ANDROID ON)
endif()

option(PS2X_VITA_CREATE_PACKAGE "Create Vita eboot/vpk targets" ON)
set(PS2X_VITA_APP_NAME "PS2 Retro X" CACHE STRING "Display name for the Vita bubble")
set(PS2X_VITA_TITLEID "RANJ00001" CACHE STRING "9-character Vita title id")
set(PS2X_VITA_VERSION "01.00" CACHE STRING "Vita app version")
set(PS2X_DEFAULT_BOOT_ELF "" CACHE STRING "Guest ELF path passed directly to main() when argv is unavailable")

if(PS2X_IS_VITA)
    if(NOT DEFINED ENV{VITASDK})
        message(FATAL_ERROR "VITASDK is not defined. Configure inside the VitaSDK environment or pass the Vita toolchain file.")
    endif()

    set(PS2X_VITASDK "$ENV{VITASDK}")

    if(NOT EXISTS "${PS2X_VITASDK}/share/vita.cmake")
        message(FATAL_ERROR "Could not find vita.cmake under ${PS2X_VITASDK}/share.")
    endif()

    include("${PS2X_VITASDK}/share/vita.cmake" REQUIRED)
else()
    include(FetchContent)
    set(FETCHCONTENT_QUIET FALSE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

    if(PS2X_IS_ANDROID)
        set(PLATFORM "Android" CACHE STRING "" FORCE)
    endif()

    FetchContent_Declare(
        raylib
        GIT_REPOSITORY "https://github.com/raysan5/raylib.git"
        GIT_TAG "5.5" # we will migrate to 4.2.0 later, trust me it will be better
        GIT_PROGRESS TRUE
    )
    FetchContent_MakeAvailable(raylib)

    if(PS2X_ENABLE_DEBUG_UI AND NOT PS2X_IS_ANDROID)
        FetchContent_Declare(
            imgui
            GIT_REPOSITORY https://github.com/ocornut/imgui.git
            GIT_TAG "v1.92.7-docking"
            GIT_SHALLOW TRUE
        )
        FetchContent_GetProperties(imgui)

        if(NOT imgui_POPULATED)
            FetchContent_Populate(imgui)
        endif()

        set(PS2X_IMGUI_SOURCE_DIR "${imgui_SOURCE_DIR}")

        add_library(imgui STATIC
            "${PS2X_IMGUI_SOURCE_DIR}/imgui.cpp"
            "${PS2X_IMGUI_SOURCE_DIR}/imgui_draw.cpp"
            "${PS2X_IMGUI_SOURCE_DIR}/imgui_tables.cpp"
            "${PS2X_IMGUI_SOURCE_DIR}/imgui_widgets.cpp"
            "${PS2X_IMGUI_SOURCE_DIR}/imgui_demo.cpp"
        )
        target_include_directories(imgui PUBLIC "${PS2X_IMGUI_SOURCE_DIR}")

        FetchContent_Declare(
            rlImGui
            GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
            GIT_TAG "Raylib_5_5"
            GIT_SHALLOW TRUE
        )
        FetchContent_GetProperties(rlImGui)

        if(NOT rlimgui_POPULATED)
            FetchContent_Populate(rlImGui)
        endif()

        set(PS2X_RLIMGUI_SOURCE_DIR "${rlimgui_SOURCE_DIR}")

        add_library(rlImGui STATIC
            "${PS2X_RLIMGUI_SOURCE_DIR}/rlImGui.cpp"
        )
        target_include_directories(rlImGui PUBLIC "${PS2X_RLIMGUI_SOURCE_DIR}")
        target_link_libraries(rlImGui PUBLIC raylib imgui)
    endif()
endif()

add_library(ps2_host_backend INTERFACE)

set(PS2X_DEFAULT_BOOT_ELF_DEFINE "")

if(PS2X_DEFAULT_BOOT_ELF)
    set(PS2X_DEFAULT_BOOT_ELF_DEFINE "${PS2X_DEFAULT_BOOT_ELF}")
    string(REPLACE "\\" "\\\\" PS2X_DEFAULT_BOOT_ELF_DEFINE "${PS2X_DEFAULT_BOOT_ELF_DEFINE}")
    string(REPLACE "\"" "\\\"" PS2X_DEFAULT_BOOT_ELF_DEFINE "${PS2X_DEFAULT_BOOT_ELF_DEFINE}")
endif()

if(PS2X_IS_VITA)
    set(PS2X_VITA_PREFIX "${PS2X_VITASDK}/arm-vita-eabi")
    set(PS2X_VITA_EXTRA_INCLUDE_DIRS "" CACHE STRING "Extra include directories for Vita host dependencies")
    set(PS2X_VITA_LIBRARY_DIR "${PS2X_VITA_PREFIX}/lib")
    set(PS2X_VITA_REQUIRED_LIBRARY_NAMES
        raylib
        SDL2
        OpenSLES
        taihen_stub
        SceAppMgr_stub
        SceCtrl_stub
        SceGxm_stub
        SceCommonDialog_stub
        SceLibKernel_stub
        SceAudio_stub
        SceTouch_stub
        SceHid_stub
        SceMotion_stub
        SceSysmodule_stub
        SceIofilemgr_stub
        SceNetCtl_stub
        SceNet_stub
        SceDisplay_stub
        SceAppUtil_stub
        SceAudioIn_stub
        ScePower_stub
        SceProcessmgr_stub
        SceIme_stub
        libIMGEGL_stub_weak
        libgpu_es4_ext_stub_weak
        libGLESv2_stub_weak
        libGL_stub_weak
        libGLESv1_CM_stub_weak
    )

    set(PS2X_VITA_INCLUDE_DIRS
        "${PS2X_VITA_PREFIX}/include"
    )

    foreach(PS2X_VITA_OPTIONAL_INCLUDE_DIR IN ITEMS
        "${PS2X_VITA_PREFIX}/include/raylib"
        "${PS2X_VITA_PREFIX}/include/SDL2")
        if(EXISTS "${PS2X_VITA_OPTIONAL_INCLUDE_DIR}")
            list(APPEND PS2X_VITA_INCLUDE_DIRS "${PS2X_VITA_OPTIONAL_INCLUDE_DIR}")
        endif()
    endforeach()

    if(PS2X_VITA_EXTRA_INCLUDE_DIRS)
        list(APPEND PS2X_VITA_INCLUDE_DIRS ${PS2X_VITA_EXTRA_INCLUDE_DIRS})
    endif()

    if(NOT EXISTS "${PS2X_VITA_PREFIX}/include/SDL2/SDL.h")
        message(FATAL_ERROR
            "Missing SDL2 headers under ${PS2X_VITA_PREFIX}/include/SDL2. "
            "Quenom/raylib-5.5-vita requires SDL2 with PVR support installed into VitaSDK.")
    endif()

    if(NOT EXISTS "${PS2X_VITA_LIBRARY_DIR}")
        message(FATAL_ERROR "Missing Vita library directory: ${PS2X_VITA_LIBRARY_DIR}")
    endif()

    function(ps2x_find_vita_library out_var library_name)
        string(MAKE_C_IDENTIFIER "${library_name}" library_id)
        set(cache_var "PS2X_VITA_LIB_${library_id}")

        find_library(${cache_var}
            NAMES "${library_name}" "${library_name}.a" "lib${library_name}.a"
            PATHS "${PS2X_VITA_LIBRARY_DIR}"
            NO_DEFAULT_PATH
        )

        if(NOT ${cache_var})
            message(FATAL_ERROR
                "Could not find Vita library '${library_name}' under ${PS2X_VITA_LIBRARY_DIR}. "
                "Install Quenom/raylib-5.5-vita and its SDL2/PVR dependencies into VitaSDK first.")
        endif()

        set(${out_var} "${${cache_var}}" PARENT_SCOPE)
    endfunction()

    set(PS2X_VITA_RESOLVED_LIBRARIES "")

    foreach(PS2X_VITA_LIBRARY_NAME IN LISTS PS2X_VITA_REQUIRED_LIBRARY_NAMES)
        ps2x_find_vita_library(PS2X_VITA_LIBRARY_PATH "${PS2X_VITA_LIBRARY_NAME}")
        list(APPEND PS2X_VITA_RESOLVED_LIBRARIES "${PS2X_VITA_LIBRARY_PATH}")
    endforeach()

    target_compile_definitions(ps2_host_backend INTERFACE PLATFORM_VITA)
    target_include_directories(ps2_host_backend INTERFACE ${PS2X_VITA_INCLUDE_DIRS})
    target_link_libraries(ps2_host_backend INTERFACE
        ${PS2X_VITA_RESOLVED_LIBRARIES}
        m
        c
        pthread
    )
else()
    target_link_libraries(ps2_host_backend INTERFACE raylib)

    if(PS2X_IS_ANDROID)
        target_link_libraries(ps2_host_backend INTERFACE log android)
    endif()
endif()

if(PS2X_IS_ANDROID)
    set(PS2X_ENABLE_FFMPEG_DEFAULT OFF)
else()
    set(PS2X_ENABLE_FFMPEG_DEFAULT ON)
endif()

option(PS2X_ENABLE_FFMPEG "Enable FFmpeg-backed MPEG video decoding" ${PS2X_ENABLE_FFMPEG_DEFAULT})

if(NOT PS2X_ENABLE_FFMPEG)
    message(STATUS "FFmpeg disabled; MPEG video decode falls back to stub frames")
    add_library(ffmpeg INTERFACE)
elseif(WIN32)
    include(ExternalProject)

    set(FFMPEG_PREBUILT_TAG "n7.1-241205")
    set(FFMPEG_PREBUILT_URL
        "https://github.com/System233/ffmpeg-msvc-prebuilt/releases/download/${FFMPEG_PREBUILT_TAG}/ffmpeg-${FFMPEG_PREBUILT_TAG}-lgpl-amd64-shared.zip")
    if(PS2X_THIRD_PARTY)
        set(FFMPEG_PREBUILT_URL "${PS2X_THIRD_PARTY}/ffmpeg")
    endif()

    set(FFMPEG_PREFIX_DIR "${CMAKE_BINARY_DIR}/ThirdParty/ffmpeg-prefix")
    set(FFMPEG_SOURCE_DIR "${FFMPEG_PREFIX_DIR}/src/ffmpeg_external")
    set(FFMPEG_INCLUDE_DIR "${FFMPEG_SOURCE_DIR}/include")
    set(FFMPEG_LIB_DIR "${FFMPEG_SOURCE_DIR}/bin")
    set(FFMPEG_BIN_DIR "${FFMPEG_SOURCE_DIR}/bin")

    ExternalProject_Add(ffmpeg_external
        URL "${FFMPEG_PREBUILT_URL}"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        PREFIX "${FFMPEG_PREFIX_DIR}"
        CONFIGURE_COMMAND ""
        BUILD_COMMAND ""
        INSTALL_COMMAND ""
        BUILD_BYPRODUCTS
        "${FFMPEG_LIB_DIR}/avcodec.lib"
        "${FFMPEG_LIB_DIR}/avformat.lib"
        "${FFMPEG_LIB_DIR}/avutil.lib"
        "${FFMPEG_LIB_DIR}/swresample.lib"
        "${FFMPEG_LIB_DIR}/swscale.lib"
    )

    # Link against the import libraries shipped with the Windows DLLs.
    add_library(ffmpeg_avcodec STATIC IMPORTED GLOBAL)
    set_target_properties(ffmpeg_avcodec PROPERTIES
        IMPORTED_LOCATION "${FFMPEG_LIB_DIR}/avcodec.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${FFMPEG_INCLUDE_DIR}"
    )
    add_dependencies(ffmpeg_avcodec ffmpeg_external)

    add_library(ffmpeg_avformat STATIC IMPORTED GLOBAL)
    set_target_properties(ffmpeg_avformat PROPERTIES
        IMPORTED_LOCATION "${FFMPEG_LIB_DIR}/avformat.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${FFMPEG_INCLUDE_DIR}"
    )
    add_dependencies(ffmpeg_avformat ffmpeg_external)

    add_library(ffmpeg_avutil STATIC IMPORTED GLOBAL)
    set_target_properties(ffmpeg_avutil PROPERTIES
        IMPORTED_LOCATION "${FFMPEG_LIB_DIR}/avutil.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${FFMPEG_INCLUDE_DIR}"
    )
    add_dependencies(ffmpeg_avutil ffmpeg_external)

    add_library(ffmpeg_swresample STATIC IMPORTED GLOBAL)
    set_target_properties(ffmpeg_swresample PROPERTIES
        IMPORTED_LOCATION "${FFMPEG_LIB_DIR}/swresample.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${FFMPEG_INCLUDE_DIR}"
    )
    add_dependencies(ffmpeg_swresample ffmpeg_external)

    add_library(ffmpeg_swscale STATIC IMPORTED GLOBAL)
    set_target_properties(ffmpeg_swscale PROPERTIES
        IMPORTED_LOCATION "${FFMPEG_LIB_DIR}/swscale.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${FFMPEG_INCLUDE_DIR}"
    )
    add_dependencies(ffmpeg_swscale ffmpeg_external)

    add_library(ffmpeg INTERFACE)
    target_link_libraries(ffmpeg INTERFACE
        ffmpeg_avcodec
        ffmpeg_avformat
        ffmpeg_avutil
        ffmpeg_swresample
        ffmpeg_swscale
        bcrypt
        secur32
        ws2_32
        user32
        advapi32
        ole32
        shell32
    )

    set(PS2X_FFMPEG_BIN_DIR "${FFMPEG_BIN_DIR}" CACHE INTERNAL "Directory containing FFmpeg runtime DLLs")
    set(PS2X_COPY_FFMPEG_DLLS_SCRIPT
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyFfmpegDlls.cmake"
        CACHE INTERNAL
        "Script used to stage FFmpeg runtime DLLs beside executables")
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET GLOBAL
        libavcodec
        libavformat
        libavutil
        libswresample
        libswscale
    )

    add_library(ffmpeg INTERFACE)
    target_link_libraries(ffmpeg INTERFACE PkgConfig::FFMPEG)
endif()

# Controllers are read through SDL3: raylib's own (GLFW) path sees some pads, such as a Switch Pro Controller
# over Bluetooth, without receiving their buttons. SDL3 is built on its own as a DLL because the Studio's
# SDL2 uses the same CMake option names. Without it, controllers are read through raylib.
option(PS2X_ENABLE_SDL3_INPUT "Read controllers through SDL3" ${WIN32})

if(PS2X_ENABLE_SDL3_INPUT AND WIN32)
    include(ExternalProject)
    set(PS2X_SDL3_DIR "${CMAKE_BINARY_DIR}/ThirdParty/sdl3")
    if(PS2X_THIRD_PARTY)
        set(PS2X_SDL3_FROM SOURCE_DIR "${PS2X_THIRD_PARTY}/SDL3")
    else()
        set(PS2X_SDL3_FROM
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG release-3.4.22
            GIT_SHALLOW TRUE
            UPDATE_DISCONNECTED TRUE)
    endif()
    ExternalProject_Add(sdl3_external
        ${PS2X_SDL3_FROM}
        PREFIX "${PS2X_SDL3_DIR}"
        INSTALL_DIR "${PS2X_SDL3_DIR}/install"
        CMAKE_ARGS
            "-DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>"
            -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
            -DSDL_AUDIO=OFF -DSDL_VIDEO=OFF -DSDL_RENDER=OFF -DSDL_GPU=OFF -DSDL_CAMERA=OFF
            -DSDL_DIALOG=OFF -DSDL_TRAY=OFF
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release --parallel
        INSTALL_COMMAND "${CMAKE_COMMAND}" --install <BINARY_DIR> --config Release
        BUILD_BYPRODUCTS "${PS2X_SDL3_DIR}/install/lib/SDL3.lib"
    )
    file(MAKE_DIRECTORY "${PS2X_SDL3_DIR}/install/include")
    add_library(ps2x_sdl3 SHARED IMPORTED GLOBAL)
    set_target_properties(ps2x_sdl3 PROPERTIES
        IMPORTED_IMPLIB "${PS2X_SDL3_DIR}/install/lib/SDL3.lib"
        IMPORTED_LOCATION "${PS2X_SDL3_DIR}/install/bin/SDL3.dll"
        INTERFACE_INCLUDE_DIRECTORIES "${PS2X_SDL3_DIR}/install/include"
    )
    add_dependencies(ps2x_sdl3 sdl3_external)
    set(PS2X_SDL3_DLL "${PS2X_SDL3_DIR}/install/bin/SDL3.dll" CACHE INTERNAL "SDL3 runtime DLL")
else()
    set(PS2X_SDL3_DLL "" CACHE INTERNAL "SDL3 runtime DLL")
endif()

function(ps2x_stage_ffmpeg_runtime_dlls target_name)
    if(NOT WIN32)
        return()
    endif()

    if(PS2X_SDL3_DLL)
        add_custom_command(
            TARGET ${target_name} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PS2X_SDL3_DLL}" "$<TARGET_FILE_DIR:${target_name}>"
            VERBATIM
        )
    endif()

    if(NOT PS2X_FFMPEG_BIN_DIR OR NOT PS2X_COPY_FFMPEG_DLLS_SCRIPT)
        return()
    endif()

    if(TARGET ffmpeg_external)
        add_dependencies(${target_name} ffmpeg_external)
    endif()

    add_custom_command(
        TARGET ${target_name} POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
        "-Dsource_dir=${PS2X_FFMPEG_BIN_DIR}"
        "-Ddest_dir=$<TARGET_FILE_DIR:${target_name}>"
        -P "${PS2X_COPY_FFMPEG_DLLS_SCRIPT}"
        VERBATIM
    )
endfunction()

add_library(ps2_runtime STATIC
    src/lib/game_overrides.cpp
    src/lib/gs/ps2_gif_arbiter.cpp
    src/lib/ps2_audio.cpp
    src/lib/ps2_audio_vag.cpp
    src/lib/ps2_audio_stream.cpp
    src/lib/gs/ps2_gs_memory.cpp
    src/lib/gs/gs_frontend.cpp
    src/lib/gs/gs_cpu_backend.cpp
    src/lib/gs/gs_vulkan.cpp
    src/lib/ps2_iop_host.cpp
    src/lib/ps2_memory.cpp
    src/lib/ps2_ipu.cpp
    src/lib/ps2_pad.cpp
    src/lib/ps2_input_config.cpp
    src/lib/modding_framework/ps2_mods.cpp
    src/lib/ps2_log_capture.cpp
    src/lib/modding_framework/ps2_game_br4.cpp
    src/lib/modding_framework/ps2_game_br4_menus.cpp
    src/lib/modding_framework/ps2_game_br4_grid.cpp
    src/lib/modding_framework/ps2_game_br4_changes.cpp
    src/lib/modding_framework/ps2_game_br4_costumes.cpp
    src/lib/modding_framework/ps2_game_br4_files.cpp
    src/lib/modding_framework/ps2_game_br4_stages.cpp
    src/lib/modding_framework/ps2_game_br4_pictures.cpp
    src/lib/modding_framework/ps2_game_br4_fight.cpp
    src/lib/modding_framework/ps2_game_br4_letters.cpp
    src/lib/modding_framework/ps2_game_br4_assets.cpp
    src/lib/modding_framework/ps2_game_br4_models.cpp
    src/lib/modding_framework/ps2_game_br4_characters.cpp
    src/lib/antialiasing/ps2_antialiasing.cpp
    src/lib/ps2_gamepad.cpp
    src/lib/ps2_rom_device.cpp
    src/lib/ps2_vfs.cpp
    src/lib/ps2_runtime.cpp
    src/lib/ps2_vif1_interpreter.cpp
    src/lib/vu/ps2_vu1_core.cpp
    src/lib/vu/ps2_vu1_upper.cpp
    src/lib/vu/ps2_vu1_lower.cpp
    src/lib/vu/ps2_vu1_recompiler.cpp
    src/lib/games_database.cpp
)

# Pictures for mods: the PNG reader and writer that come with raylib.
if(raylib_SOURCE_DIR)
    set_source_files_properties(src/lib/modding_framework/ps2_game_br4_assets.cpp PROPERTIES
        INCLUDE_DIRECTORIES "${raylib_SOURCE_DIR}/src/external"
        SKIP_UNITY_BUILD_INCLUSION TRUE
    )
endif()

if(PS2X_ENABLE_RUNTIME_LOGS)
    target_compile_definitions(ps2_runtime PUBLIC
        PS2_RUNTIME_LOGS=1
    )
endif()

if(PS2X_ENABLE_AGRESSIVE_LOGS)
    target_compile_definitions(ps2_runtime PUBLIC
        AGRESSIVE_LOGS=1
        PS2_FUNCTION_LOG_TRACKER=1
    )
endif()

if(PS2X_ENABLE_IOP_RPC_TRACE)
    target_compile_definitions(ps2_runtime PUBLIC
        PS2X_ENABLE_IOP_RPC_TRACE=1
    )
else()
    target_compile_definitions(ps2_runtime PUBLIC
        PS2X_ENABLE_IOP_RPC_TRACE=0
    )
endif()

if(PS2X_STRICT_RETURN_DIAGNOSTICS)
    target_compile_definitions(ps2_runtime PUBLIC
        PS2X_STRICT_RETURN_DIAGNOSTICS=1
    )
endif()

target_compile_definitions(ps2_runtime PRIVATE
    PS2X_HAS_FFMPEG=$<BOOL:${PS2X_ENABLE_FFMPEG}>
)

file(GLOB_RECURSE KERNEL_SRC_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/lib/Kernel/*.cpp"
)

target_sources(ps2_runtime PRIVATE
    ${KERNEL_SRC_FILES}
)

file(GLOB RUNNER_SRC_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/runner/*.cpp"
)

set(RUNNER_MAIN_CPP "${CMAKE_CURRENT_SOURCE_DIR}/src/runner/main.cpp")
set(ROOT_MAIN_CPP "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

if(EXISTS "${RUNNER_MAIN_CPP}")
    list(APPEND RUNNER_SRC_FILES "${RUNNER_MAIN_CPP}")
elseif(EXISTS "${ROOT_MAIN_CPP}")
    list(APPEND RUNNER_SRC_FILES "${ROOT_MAIN_CPP}")
endif()

if(PS2X_IS_ANDROID)
    add_library(ps2EntryRunner SHARED
        ${RUNNER_SRC_FILES}
    )

    target_link_options(ps2EntryRunner PRIVATE "-Wl,--undefined=ANativeActivity_onCreate")
else()
    add_executable(ps2EntryRunner
        ${RUNNER_SRC_FILES}
    )
endif()

if(PS2X_ENABLE_RUNNER_UNITY_BUILD)
    set_target_properties(ps2EntryRunner PROPERTIES
        UNITY_BUILD ON
        UNITY_BUILD_BATCH_SIZE "${PS2X_RUNNER_UNITY_BUILD_BATCH_SIZE}"
    )
endif()

if(PS2X_ENABLE_RUNNER_PCH)
    set(PS2X_RUNNER_PCH_HEADERS
        "${CMAKE_CURRENT_SOURCE_DIR}/include/ps2_runtime_macros.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/ps2_runtime.h"
    )

    foreach(PS2X_RUNNER_GENERATED_HEADER IN ITEMS
        "${CMAKE_CURRENT_SOURCE_DIR}/include/ps2_recompiled_functions.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/ps2_recompiled_stubs.h")
        if(EXISTS "${PS2X_RUNNER_GENERATED_HEADER}")
            list(APPEND PS2X_RUNNER_PCH_HEADERS "${PS2X_RUNNER_GENERATED_HEADER}")
        endif()
    endforeach()

    list(APPEND PS2X_RUNNER_PCH_HEADERS
        "${CMAKE_CURRENT_SOURCE_DIR}/include/ps2_syscalls.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/ps2_stubs.h"
    )

    target_precompile_headers(ps2EntryRunner PRIVATE ${PS2X_RUNNER_PCH_HEADERS})
endif()

if(PS2X_DEFAULT_BOOT_ELF_DEFINE)
    target_compile_definitions(ps2EntryRunner PRIVATE
        PS2X_DEFAULT_BOOT_ELF="${PS2X_DEFAULT_BOOT_ELF_DEFINE}"
    )
endif()

if(MSVC)
    target_compile_options(ps2EntryRunner PRIVATE /FS)
endif()

target_include_directories(ps2_runtime PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/Kernel
)

target_link_libraries(ps2_runtime PUBLIC ps2_host_backend ffmpeg ps2_iop)
if(TARGET ps2x_sdl3)
    # Only ps2_gamepad.cpp sees SDL, so the rest keeps its compile settings.
    add_dependencies(ps2_runtime sdl3_external)
    target_link_libraries(ps2_runtime PRIVATE ps2x_sdl3)
    set_source_files_properties(src/lib/ps2_gamepad.cpp PROPERTIES COMPILE_DEFINITIONS PS2X_HAS_SDL3=1)
endif()
target_link_libraries(ps2EntryRunner
    PRIVATE
    ps2_runtime
)

# Vulkan renderer: PCSX2's GS built from ../../pcsx2-src or third_party (ps2xGSBridge). Only gs_vulkan.cpp sees
# it, so nothing else changes its compile settings. Needs the PCSX2 sources, and shaderc in deps/ or third_party.
set(PS2X_GS_BRIDGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ps2xGSBridge")
if(WIN32 AND PS2X_ENABLE_DEBUG_UI AND EXISTS "${PS2X_GS_BRIDGE_DIR}/CMakeLists.txt"
   AND (PS2X_THIRD_PARTY
        OR (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../pcsx2-src/pcsx2/GS/GSState.cpp"
            AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../deps/shaderc/bin/shaderc_shared.dll")))
    set(IMGUI_DIR "${PS2X_IMGUI_SOURCE_DIR}")
    add_subdirectory("${PS2X_GS_BRIDGE_DIR}" "${CMAKE_BINARY_DIR}/ps2xGSBridge")
    target_link_libraries(ps2_runtime PRIVATE ps2x_gsbridge)
    set_source_files_properties(src/lib/gs/gs_vulkan.cpp PROPERTIES COMPILE_DEFINITIONS PS2X_HAS_GS_BRIDGE=1)
    # Check program for the Vulkan -> window picture path (not part of the game).
    add_executable(gsbridge_sharecheck EXCLUDE_FROM_ALL "${PS2X_GS_BRIDGE_DIR}/tools/sharecheck.cpp")
    target_link_libraries(gsbridge_sharecheck PRIVATE ps2_runtime raylib)
    set_target_properties(gsbridge_sharecheck PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ps2xGSBridge/$<CONFIG>")
    ps2x_gsbridge_copy_runtime_files(gsbridge_sharecheck)
endif()

# Example mod (examples/mods/hello_mod): built on request, into the game's mods folder.
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods")
    add_library(ps2x_hello_mod SHARED EXCLUDE_FROM_ALL examples/mods/hello_mod/hello_mod.c)
    target_include_directories(ps2x_hello_mod PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_hello_mod PROPERTIES OUTPUT_NAME hello_mod PREFIX "")
    add_custom_command(TARGET ps2x_hello_mod POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/hello_mod"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_hello_mod>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/hello_mod/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/hello_mod/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/hello_mod/")
    add_library(ps2x_match_info SHARED EXCLUDE_FROM_ALL examples/mods/match_info/match_info.c)
    target_include_directories(ps2x_match_info PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_match_info PROPERTIES OUTPUT_NAME match_info PREFIX "")
    add_custom_command(TARGET ps2x_match_info POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/match_info"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_match_info>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/match_info/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/match_info/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/match_info/")

    add_library(ps2x_session_recorder SHARED EXCLUDE_FROM_ALL examples/mods/session_recorder/session_recorder.cpp)
    target_include_directories(ps2x_session_recorder PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    target_compile_features(ps2x_session_recorder PRIVATE cxx_std_20)
    set_target_properties(ps2x_session_recorder PROPERTIES OUTPUT_NAME session_recorder PREFIX "")
    add_custom_command(TARGET ps2x_session_recorder POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/session_recorder"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_session_recorder>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/session_recorder/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/session_recorder/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/session_recorder/")

    add_library(ps2x_screen_info SHARED EXCLUDE_FROM_ALL examples/mods/screen_info/screen_info.c)
    target_include_directories(ps2x_screen_info PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_screen_info PROPERTIES OUTPUT_NAME screen_info PREFIX "")
    add_custom_command(TARGET ps2x_screen_info POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/screen_info"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_screen_info>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/screen_info/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/screen_info/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/screen_info/")

    add_library(ps2x_hud_layout SHARED EXCLUDE_FROM_ALL examples/mods/hud_layout/hud_layout.c)
    target_include_directories(ps2x_hud_layout PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_hud_layout PROPERTIES OUTPUT_NAME hud_layout PREFIX "")
    add_custom_command(TARGET ps2x_hud_layout POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/hud_layout"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_hud_layout>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/hud_layout/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/hud_layout/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/hud_layout/")

    add_library(ps2x_secret_fighters SHARED EXCLUDE_FROM_ALL examples/mods/secret_fighters/secret_fighters.c)
    target_include_directories(ps2x_secret_fighters PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_secret_fighters PROPERTIES OUTPUT_NAME secret_fighters PREFIX "")
    add_custom_command(TARGET ps2x_secret_fighters POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/secret_fighters"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_secret_fighters>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/secret_fighters/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/secret_fighters/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/secret_fighters/")

    add_library(ps2x_team_battle SHARED EXCLUDE_FROM_ALL examples/mods/team_battle/team_battle.c)
    target_include_directories(ps2x_team_battle PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_team_battle PROPERTIES OUTPUT_NAME team_battle PREFIX "")
    add_custom_command(TARGET ps2x_team_battle POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/team_battle"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_team_battle>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/team_battle/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/team_battle/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/team_battle/")

    add_library(ps2x_dev_menus SHARED EXCLUDE_FROM_ALL examples/mods/dev_menus/dev_menus.c)
    target_include_directories(ps2x_dev_menus PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_dev_menus PROPERTIES OUTPUT_NAME dev_menus PREFIX "")
    add_custom_command(TARGET ps2x_dev_menus POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/dev_menus"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_dev_menus>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/dev_menus/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/dev_menus/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/dev_menus/")

    add_library(ps2x_dev_menus_fixed SHARED EXCLUDE_FROM_ALL examples/mods/dev_menus_fixed/dev_menus_fixed.c)
    target_include_directories(ps2x_dev_menus_fixed PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_dev_menus_fixed PROPERTIES OUTPUT_NAME dev_menus_fixed PREFIX "")
    add_custom_command(TARGET ps2x_dev_menus_fixed POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/dev_menus_fixed"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_dev_menus_fixed>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/dev_menus_fixed/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/dev_menus_fixed/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/dev_menus_fixed/")

    add_library(ps2x_state_probe SHARED EXCLUDE_FROM_ALL examples/mods/state_probe/state_probe.c)
    target_include_directories(ps2x_state_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_state_probe PROPERTIES OUTPUT_NAME state_probe PREFIX "")
    add_custom_command(TARGET ps2x_state_probe POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/state_probe"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_state_probe>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/state_probe/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/state_probe/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/state_probe/")

    add_library(ps2x_screen_snap SHARED EXCLUDE_FROM_ALL examples/mods/screen_snap/screen_snap.c)
    target_include_directories(ps2x_screen_snap PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_screen_snap PROPERTIES OUTPUT_NAME screen_snap PREFIX "")
    add_custom_command(TARGET ps2x_screen_snap POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/screen_snap"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_screen_snap>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/screen_snap/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/screen_snap/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/screen_snap/")

    add_library(ps2x_ui_watch SHARED EXCLUDE_FROM_ALL examples/mods/ui_watch/ui_watch.c)
    target_include_directories(ps2x_ui_watch PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_ui_watch PROPERTIES OUTPUT_NAME ui_watch PREFIX "")
    add_custom_command(TARGET ps2x_ui_watch POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/ui_watch"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_ui_watch>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/ui_watch/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/ui_watch/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/ui_watch/")

    add_library(ps2x_file_trace SHARED EXCLUDE_FROM_ALL examples/mods/file_trace/file_trace.c)
    target_include_directories(ps2x_file_trace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_file_trace PROPERTIES OUTPUT_NAME file_trace PREFIX "")
    add_custom_command(TARGET ps2x_file_trace POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/file_trace"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_file_trace>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/file_trace/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/file_trace/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/file_trace/")

    add_library(ps2x_pause_extras SHARED EXCLUDE_FROM_ALL examples/mods/pause_extras/pause_extras.c)
    target_include_directories(ps2x_pause_extras PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_pause_extras PROPERTIES OUTPUT_NAME pause_extras PREFIX "")
    add_custom_command(TARGET ps2x_pause_extras POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/pause_extras"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_pause_extras>" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/pause_extras/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/pause_extras/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/mods/pause_extras/mod.ini")

    add_library(ps2x_menu_test_a SHARED EXCLUDE_FROM_ALL examples/mods/menu_test/menu_test.c)
    target_include_directories(ps2x_menu_test_a PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_menu_test_a PROPERTIES OUTPUT_NAME menu_test_a PREFIX "")
    add_custom_command(TARGET ps2x_menu_test_a POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/menu_test_a"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_menu_test_a>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/menu_test_a/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/menu_test/menu_test_a.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/menu_test_a/mod.ini")

    add_library(ps2x_menu_test_b SHARED EXCLUDE_FROM_ALL examples/mods/menu_test/menu_test.c)
    target_include_directories(ps2x_menu_test_b PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    target_compile_definitions(ps2x_menu_test_b PRIVATE MENU_TEST_B)
    set_target_properties(ps2x_menu_test_b PROPERTIES OUTPUT_NAME menu_test_b PREFIX "")
    add_custom_command(TARGET ps2x_menu_test_b POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/menu_test_b"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_menu_test_b>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/menu_test_b/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/menu_test/menu_test_b.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/menu_test_b/mod.ini")

    add_library(ps2x_shadow_xion SHARED EXCLUDE_FROM_ALL examples/mods/shadow_xion/shadow_xion.c)
    target_include_directories(ps2x_shadow_xion PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_shadow_xion PROPERTIES OUTPUT_NAME shadow_xion PREFIX "")
    add_custom_command(TARGET ps2x_shadow_xion POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/shadow_xion"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_shadow_xion>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/shadow_xion/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/shadow_xion/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/shadow_xion/"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/shadow_xion/pictures" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/shadow_xion/pictures")

    add_library(ps2x_grid_test_a SHARED EXCLUDE_FROM_ALL examples/mods/grid_test/grid_test.c)
    target_include_directories(ps2x_grid_test_a PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_grid_test_a PROPERTIES OUTPUT_NAME grid_test_a PREFIX "")
    add_custom_command(TARGET ps2x_grid_test_a POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/grid_test_a"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_grid_test_a>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/grid_test_a/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/grid_test/grid_test_a.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/grid_test_a/mod.ini")

    add_library(ps2x_grid_test_b SHARED EXCLUDE_FROM_ALL examples/mods/grid_test/grid_test.c)
    target_include_directories(ps2x_grid_test_b PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    target_compile_definitions(ps2x_grid_test_b PRIVATE GRID_TEST_B)
    set_target_properties(ps2x_grid_test_b PROPERTIES OUTPUT_NAME grid_test_b PREFIX "")
    add_custom_command(TARGET ps2x_grid_test_b POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/grid_test_b"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_grid_test_b>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/grid_test_b/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/grid_test/grid_test_b.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/grid_test_b/mod.ini")

    add_library(ps2x_seq_trace SHARED EXCLUDE_FROM_ALL examples/mods/seq_trace/seq_trace.c)
    target_include_directories(ps2x_seq_trace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_seq_trace PROPERTIES OUTPUT_NAME seq_trace PREFIX "")
    add_custom_command(TARGET ps2x_seq_trace POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/seq_trace"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_seq_trace>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/seq_trace/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/seq_trace/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/seq_trace/")

    add_library(ps2x_hud_probe SHARED EXCLUDE_FROM_ALL examples/mods/hud_probe/hud_probe.c)
    target_include_directories(ps2x_hud_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_hud_probe PROPERTIES OUTPUT_NAME hud_probe PREFIX "")
    add_custom_command(TARGET ps2x_hud_probe POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/hud_probe"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_hud_probe>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/hud_probe/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/hud_probe/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/hud_probe/")

    # Developer mod (examples/mods/call_trace): into devmods, which the game only loads with
    # PS2X_MODS_DIR pointing at it.
    add_library(ps2x_call_trace SHARED EXCLUDE_FROM_ALL examples/mods/call_trace/call_trace.c)
    target_include_directories(ps2x_call_trace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/modding_framework)
    set_target_properties(ps2x_call_trace PROPERTIES OUTPUT_NAME call_trace PREFIX "")
    add_custom_command(TARGET ps2x_call_trace POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/call_trace"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ps2x_call_trace>" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/call_trace/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/call_trace/mod.ini" "$<TARGET_FILE_DIR:ps2EntryRunner>/devmods/call_trace/")
endif()

if(PS2X_ENABLE_DEBUG_UI AND NOT PS2X_IS_VITA AND NOT PS2X_IS_ANDROID)
    target_sources(ps2EntryRunner PRIVATE
        src/lib/ps2_debug_panel.cpp
        src/lib/ps2_game_menu.cpp
    )
    target_link_libraries(ps2EntryRunner PRIVATE rlImGui imgui)
    target_compile_definitions(ps2EntryRunner PRIVATE PS2X_ENABLE_DEBUG_UI=1)
endif()

# With PCSX2's renderers everything goes into the exe; else the DLLs are put next to it.
option(PS2X_PACK_FILES "Put the DLLs and shaders into ps2EntryRunner.exe" ON)
if(MSVC AND TARGET ps2x_gsbridge AND PS2X_PACK_FILES)
    set(PS2X_PACKED_DLLS "${PS2X_GSBRIDGE_SHADERC_DIR}/bin/shaderc_shared.dll")
    set(PS2X_DELAYED_DLLS "")
    if(PS2X_GSBRIDGE_DXC_DIR)
        list(APPEND PS2X_PACKED_DLLS "${PS2X_GSBRIDGE_DXC_DIR}/dxcompiler.dll" "${PS2X_GSBRIDGE_DXC_DIR}/dxil.dll")
    endif()
    if(PS2X_SDL3_DLL)
        list(APPEND PS2X_PACKED_DLLS "${PS2X_SDL3_DLL}")
        list(APPEND PS2X_DELAYED_DLLS SDL3.dll)
        add_dependencies(ps2EntryRunner sdl3_external)
    endif()
    if(PS2X_ENABLE_FFMPEG)
        # avcodec, what it asks for itself, and swscale. The rest of the download is for things the game does not do.
        foreach(dll avcodec-61 avutil-59 swresample-5 swscale-8 libwebp libwebpmux libsharpyuv jxl jxl_cms jxl_threads
                brotlicommon brotlidec brotlienc zlib1)
            list(APPEND PS2X_PACKED_DLLS "${PS2X_FFMPEG_BIN_DIR}/${dll}.dll")
        endforeach()
        list(APPEND PS2X_DELAYED_DLLS avcodec-61.dll avutil-59.dll swscale-8.dll)
        add_dependencies(ps2EntryRunner ffmpeg_external)
    endif()
    include(cmake/PackFiles.cmake)
    ps2x_pack_files(ps2EntryRunner DLLS ${PS2X_PACKED_DLLS} DELAY ${PS2X_DELAYED_DLLS}
        FOLDER "${PS2X_GSBRIDGE_PCSX2_SRC}/bin/resources/shaders" AS resources/shaders)
else()
    ps2x_stage_ffmpeg_runtime_dlls(ps2EntryRunner)
    if(TARGET ps2x_gsbridge)
        ps2x_gsbridge_copy_runtime_files(ps2EntryRunner)
    endif()
endif()

if(PS2X_IS_VITA)
    set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d PARENTAL_LEVEL=1") 
    set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")

    if(PS2X_VITA_CREATE_PACKAGE)
        set(PS2X_VITA_VPK_FILES "")

        foreach(PS2X_VITA_MODULE IN ITEMS
            libgpu_es4_ext.suprx
            libIMGEGL.suprx
            libGLESv2.suprx
            libpvrPSP2_WSEGL.suprx
            libGL.suprx)
            set(PS2X_VITA_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/vita/module/${PS2X_VITA_MODULE}")

            if(EXISTS "${PS2X_VITA_MODULE_PATH}")
                list(APPEND PS2X_VITA_VPK_FILES FILE "${PS2X_VITA_MODULE_PATH}" "module/${PS2X_VITA_MODULE}")
            else()
                message(WARNING
                    "Missing ${PS2X_VITA_MODULE_PATH}; the vpk will rely on ur0:data/external/ for it")
            endif()
        endforeach()

        vita_create_self(eboot.bin ps2EntryRunner UNSAFE)
        vita_create_vpk(ps2EntryRunner.vpk ${PS2X_VITA_TITLEID} eboot.bin
            VERSION ${PS2X_VITA_VERSION}
            NAME ${PS2X_VITA_APP_NAME}
            ${PS2X_VITA_VPK_FILES}
        )
    endif()
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    EnableFastReleaseMode(ps2_runtime)
    EnableFastReleaseMode(ps2EntryRunner)

    if(WIN32 AND NOT PS2X_SHOW_WINDOWS_CONSOLE)
        if(MSVC)
            target_link_options(ps2EntryRunner PRIVATE
                $<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>:/SUBSYSTEM:WINDOWS>
                $<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>:/ENTRY:mainCRTStartup>
            )
        elseif(MINGW)
            target_link_options(ps2EntryRunner PRIVATE
                $<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>:-mwindows>
            )
        endif()
    endif()
endif()

# Work around WinAPI vs raylib symbol clash for CloseWindow on x64
if(MSVC)
    target_link_options(ps2EntryRunner PRIVATE "/FORCE:MULTIPLE")
endif()

# Vita: Work around for GCC 10's LTO plugin
if(PS2X_IS_VITA)
    target_link_options(ps2EntryRunner PRIVATE "-Wl,--allow-multiple-definition")
    target_sources(ps2EntryRunner PRIVATE src/lib/ps2_vita_runtime.cpp)
    set_source_files_properties(src/lib/ps2_vita_runtime.cpp PROPERTIES
        SKIP_UNITY_BUILD_INCLUSION TRUE
        COMPILE_OPTIONS "-fno-lto"
    )
endif()

if(PS2X_IS_ANDROID)
    target_sources(ps2EntryRunner PRIVATE src/lib/ps2_android_runtime.cpp)
endif()

install(TARGETS ps2_runtime ps2EntryRunner
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

if(WIN32 AND PS2X_ENABLE_FFMPEG)
    install(DIRECTORY "${FFMPEG_BIN_DIR}/"
        DESTINATION bin
        FILES_MATCHING
        PATTERN "*.dll"
    )
endif()

install(DIRECTORY include/
    DESTINATION include
)
