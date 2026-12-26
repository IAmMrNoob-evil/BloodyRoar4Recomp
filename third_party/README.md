# Parts of other projects

What the build needs from other projects, so that nothing has to be downloaded while installing. Only the parts that
are used are here; everything else is in the projects themselves. Each folder has its project's license in it.

| Folder | What for | Version | License |
|---|---|---|---|
| `pcsx2` | Draws the picture (Vulkan, Direct3D 11 and 12) | [`13d12a0`](https://github.com/PCSX2/pcsx2/commit/13d12a034773fcc2c7f2199766277cae900eda85) | GPL-3.0+, its own libraries in `LICENSES-pcsx2.html` |
| `shaderc` | Compiles the shaders for Vulkan. **Ready-made DLL** | [2026.2](https://github.com/google/shaderc/tree/v2026.2) | Apache-2.0 and others |
| `ffmpeg` | Plays the videos. **Ready-made DLLs** | [7.1](https://github.com/FFmpeg/FFmpeg/tree/n7.1) | LGPL-2.1+, the rest in `LICENSES.txt` |
| `SDL3` | Controllers | [3.4.22](https://github.com/libsdl-org/SDL/tree/release-3.4.22) | zlib |
| `raylib` | Window and sound | [5.5](https://github.com/raysan5/raylib/tree/5.5) | zlib |
| `imgui` | The F2 menu | [1.92.7-docking](https://github.com/ocornut/imgui/tree/v1.92.7-docking) | MIT |
| `rlImGui` | Shows imgui in raylib | [Raylib_5_5](https://github.com/raylib-extras/rlImGui/tree/Raylib_5_5) | zlib |
| `elfio` | Recompiler: reads the game's program | [3.12](https://github.com/serge1/ELFIO/tree/Release_3.12) | MIT |
| `libdwarf` | Recompiler: reads debug information | [2.2.0](https://github.com/davea42/libdwarf-code/tree/v2.2.0) | LGPL-2.1 |
| `rabbitizer` | Recompiler: reads MIPS instructions | [1.14.3](https://github.com/Decompollaborate/rabbitizer/tree/1.14.3) | MIT |
| `toml11` | Recompiler: reads its settings | [4.4.0](https://github.com/ToruNiina/toml11/tree/v4.4.0) | MIT |
| `fmt` | Text formatting | [12.1.0](https://github.com/fmtlib/fmt/tree/12.1.0) | MIT |

## What was changed

- **pcsx2**: `pcsx2-changes.patch` is already in it. Many of its files are left out.
- **shaderc**: built from its source with `shaderc/changes.patch`, the change PCSX2 uses, the way PCSX2's
  `build-dependencies.bat` does it. It has glslang, SPIRV-Headers and SPIRV-Tools in it.
- **ffmpeg**: some files of
  [ffmpeg-n7.1-241205-lgpl-amd64-shared.zip](https://github.com/System233/ffmpeg-msvc-prebuilt/releases/tag/n7.1-241205),
  not changed. How it was built and its source are there. You can put your own build of the same version in its place.
- The others are only missing files that are not needed, such as tests, examples and code for other systems.
