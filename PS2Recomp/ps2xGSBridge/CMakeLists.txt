# PCSX2's GS (graphics) core and its Vulkan renderer, built as one static library
# the runtime links against. PCSX2 is GPL-3.0+, the same licence as PS2Recomp.
# The PCSX2 sources stay as they are in pcsx2-src or third_party/pcsx2; everything PCSX2's GS
# expects from the rest of the emulator is replaced in src/ (stubs, settings, glue).
cmake_minimum_required(VERSION 3.20)
project(ps2xGSBridge CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(PCSX2_SRC "${CMAKE_CURRENT_LIST_DIR}/../../pcsx2-src" ABSOLUTE)
get_filename_component(SHADERC_DIR "${CMAKE_CURRENT_LIST_DIR}/../../deps/shaderc" ABSOLUTE)
if(PS2X_THIRD_PARTY)
    set(PCSX2_SRC "${PS2X_THIRD_PARTY}/pcsx2")
    set(SHADERC_DIR "${PS2X_THIRD_PARTY}/shaderc")
endif()
set(P ${PCSX2_SRC}/pcsx2)
set(C ${PCSX2_SRC}/common)
set(T ${PCSX2_SRC}/3rdparty)
if(NOT IMGUI_DIR)
    get_filename_component(IMGUI_DIR "${CMAKE_CURRENT_LIST_DIR}/../out/build/_deps/imgui-src" ABSOLUTE)
endif()

set(GSB_COMMON
    ${C}/AlignedMalloc.cpp ${C}/Assertions.cpp ${C}/Console.cpp ${C}/DynamicLibrary.cpp
    ${C}/Error.cpp ${C}/FastJmp.cpp ${C}/FileSystem.cpp ${C}/HostSys.cpp ${C}/MemorySettingsInterface.cpp
    ${C}/MD5Digest.cpp ${C}/Perf.cpp ${C}/ProgressCallback.cpp ${C}/ReadbackSpinManager.cpp
    ${C}/Semaphore.cpp ${C}/SettingsWrapper.cpp ${C}/SmallString.cpp ${C}/StringUtil.cpp
    ${C}/TextureDecompress.cpp ${C}/Timer.cpp ${C}/WindowInfo.cpp
    ${C}/Windows/WinHostSys.cpp ${C}/Windows/WinMisc.cpp ${C}/Windows/WinThreads.cpp
    ${C}/emitter/bmi.cpp ${C}/emitter/fpu.cpp ${C}/emitter/groups.cpp ${C}/emitter/jmp.cpp
    ${C}/emitter/legacy.cpp ${C}/emitter/legacy_sse.cpp ${C}/emitter/movs.cpp ${C}/emitter/simd.cpp
    ${C}/emitter/x86emitter.cpp
)

set(GSB_GS
    ${P}/Pcsx2Config.cpp ${P}/SourceLog.cpp ${P}/GS/GSClut.cpp ${P}/GS/GSDrawingContext.cpp ${P}/GS/GSDrawingEnvironment.cpp
    ${P}/GS/GSLocalMemory.cpp ${P}/GS/GSPerfMon.cpp ${P}/GS/GSRingHeap.cpp ${P}/GS/GSState.cpp
    ${P}/GS/GSTables.cpp ${P}/GS/GSUtil.cpp ${P}/GS/GSVector.cpp ${P}/GS/MultiISA.cpp
    ${P}/GS/GSBlock.cpp ${P}/GS/GSLocalMemoryMultiISA.cpp ${P}/GS/GSXXH.cpp
    ${P}/GS/Renderers/Common/GSDevice.cpp ${P}/GS/Renderers/Common/GSDirtyRect.cpp
    ${P}/GS/Renderers/Common/GSFunctionMap.cpp ${P}/GS/Renderers/Common/GSRenderer.cpp
    ${P}/GS/Renderers/Common/GSTexture.cpp ${P}/GS/Renderers/Common/GSVertexTrace.cpp
    ${P}/GS/Renderers/Common/GSVertexTraceFMM.cpp
    ${P}/GS/Renderers/Null/GSRendererNull.cpp
    ${P}/GS/Renderers/HW/GSHwHack.cpp ${P}/GS/Renderers/HW/GSRendererHW.cpp
    ${P}/GS/Renderers/HW/GSTextureCache.cpp
    ${P}/GS/Renderers/HW/GSRendererHWMultiISA.cpp
    ${P}/GS/Renderers/SW/GSTextureCacheSW.cpp ${P}/GS/Renderers/SW/GSDrawScanline.cpp
    ${P}/GS/Renderers/SW/GSRasterizer.cpp ${P}/GS/Renderers/SW/GSRendererSW.cpp
    ${P}/GS/Renderers/SW/GSDrawScanlineCodeGenerator.all.cpp
    ${P}/GS/Renderers/SW/GSSetupPrimCodeGenerator.all.cpp
    ${P}/GS/Renderers/Vulkan/GSDeviceVK.cpp ${P}/GS/Renderers/Vulkan/GSTextureVK.cpp
    ${P}/GS/Renderers/Vulkan/vk_mem_alloc.cpp ${P}/GS/Renderers/Vulkan/VKBuilders.cpp
    ${P}/GS/Renderers/Vulkan/VKLoader.cpp ${P}/GS/Renderers/Vulkan/VKShaderCache.cpp
    ${P}/GS/Renderers/Vulkan/VKStreamBuffer.cpp ${P}/GS/Renderers/Vulkan/VKSwapChain.cpp
    ${P}/GS/Renderers/DX11/D3D.cpp ${P}/GS/Renderers/DX11/D3D11ShaderCache.cpp
    ${P}/GS/Renderers/DX11/GSDevice11.cpp ${P}/GS/Renderers/DX11/GSTexture11.cpp
    ${P}/GS/Renderers/DX12/D3D12Builders.cpp ${P}/GS/Renderers/DX12/D3D12DescriptorHeapManager.cpp
    ${P}/GS/Renderers/DX12/D3D12ShaderCache.cpp ${P}/GS/Renderers/DX12/D3D12StreamBuffer.cpp
    ${P}/GS/Renderers/DX12/GSDevice12.cpp ${P}/GS/Renderers/DX12/GSTexture12.cpp
    ${T}/d3d12memalloc/src/D3D12MemAlloc.cpp
)

file(GLOB GSB_OWN CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp)

set(CPUINFO_LIBRARY_TYPE static CACHE STRING "" FORCE)
set(CPUINFO_LOG_TO_STDIO ON CACHE BOOL "" FORCE)
add_subdirectory(${T}/cpuinfo ${CMAKE_CURRENT_BINARY_DIR}/cpuinfo EXCLUDE_FROM_ALL)

# fmt: share the parent build's copy when it has one (one fmt per program), else build PCSX2's.
if(NOT TARGET fmt::fmt)
    list(APPEND GSB_COMMON ${T}/fmt/src/format.cc ${T}/fmt/src/os.cc)
endif()

add_library(ps2x_gsbridge STATIC ${GSB_COMMON} ${GSB_GS} ${GSB_OWN})
if(TARGET fmt::fmt)
    target_link_libraries(ps2x_gsbridge PUBLIC fmt::fmt)
else()
    target_include_directories(ps2x_gsbridge PRIVATE ${T}/fmt/include)
endif()

# Our own headers come first so they can stand in for PCSX2 headers we replace.
target_include_directories(ps2x_gsbridge
    PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/src/shim
        ${P} ${PCSX2_SRC}
        ${T}/include ${T}/fast_float/include ${T}/xbyak
        ${T}/vulkan/include ${IMGUI_DIR} ${T}/rapidjson/include ${T}/simpleini/include
        ${SHADERC_DIR}/include ${CMAKE_CURRENT_LIST_DIR}/../../deps/src/shaderc-2026.2/libshaderc/include
        ${T}/winwil/include ${T}/d3d12memalloc/include
    PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}/include)

target_compile_definitions(ps2x_gsbridge PRIVATE
    _M_X86=1 __SSE4_1__=1 PCSX2_CORE ENABLE_VULKAN VK_NO_PROTOTYPES
    _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE
    FMT_UNICODE=0 ST_NO_EXCEPTION_HANDLING
    GSVertex=Pcsx2GSVertex
    $<$<CONFIG:Release>:PCSX2_DEVBUILD=0>)

if(MSVC)
    target_compile_options(ps2x_gsbridge PRIVATE /Zc:__cplusplus /Zc:preprocessor /permissive- /utf-8 /W0 /MP /bigobj)
endif()

target_link_libraries(ps2x_gsbridge PUBLIC cpuinfo OneCore.lib pathcch.lib winmm.lib
    d3d11.lib d3d12.lib dxgi.lib dxguid.lib d3dcompiler.lib dxcompiler.lib delayimp.lib)
# The DXC shader compiler (dxcompiler.dll, from the Windows SDK) is only needed for Direct3D 12 with
# shader model 6.5; load it only then, so the game starts without it.
target_link_options(ps2x_gsbridge INTERFACE /DELAYLOAD:dxcompiler.dll)
if(TARGET imgui)
    target_link_libraries(ps2x_gsbridge PRIVATE imgui)
endif()

# Links the library alone, so missing pieces show up without building the game.
add_executable(gsbridge_linkcheck ${CMAKE_CURRENT_LIST_DIR}/tools/linkcheck.cpp
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp)
target_include_directories(gsbridge_linkcheck PRIVATE ${IMGUI_DIR})
target_link_libraries(gsbridge_linkcheck PRIVATE ps2x_gsbridge)
set_target_properties(gsbridge_linkcheck PROPERTIES EXCLUDE_FROM_ALL ON)
# Commands cut at every place, as DMA can do.
add_executable(gsbridge_splitcheck ${CMAKE_CURRENT_LIST_DIR}/tools/splitcheck.cpp
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp)
target_include_directories(gsbridge_splitcheck PRIVATE ${IMGUI_DIR})
target_link_libraries(gsbridge_splitcheck PRIVATE ps2x_gsbridge)
set_target_properties(gsbridge_splitcheck PROPERTIES EXCLUDE_FROM_ALL ON)

# Files the GS needs next to any exe that links it: PCSX2's shader sources and shaderc.
set(PS2X_GSBRIDGE_PCSX2_SRC "${PCSX2_SRC}" CACHE INTERNAL "")
set(PS2X_GSBRIDGE_SHADERC_DIR "${SHADERC_DIR}" CACHE INTERNAL "")
# Direct3D 12's shader compiler and signer, from the installed Windows SDK (Microsoft redistributables).
file(GLOB PS2X_GSBRIDGE_DXC_DIRS "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
list(SORT PS2X_GSBRIDGE_DXC_DIRS)
list(REVERSE PS2X_GSBRIDGE_DXC_DIRS)
set(PS2X_GSBRIDGE_DXC_DIR "")
foreach(dir ${PS2X_GSBRIDGE_DXC_DIRS})
    if(NOT PS2X_GSBRIDGE_DXC_DIR AND EXISTS "${dir}/dxcompiler.dll" AND EXISTS "${dir}/dxil.dll")
        set(PS2X_GSBRIDGE_DXC_DIR "${dir}")
    endif()
endforeach()
set(PS2X_GSBRIDGE_DXC_DIR "${PS2X_GSBRIDGE_DXC_DIR}" CACHE INTERNAL "")
function(ps2x_gsbridge_copy_runtime_files target)
    if(PS2X_GSBRIDGE_DXC_DIR)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PS2X_GSBRIDGE_DXC_DIR}/dxcompiler.dll" "${PS2X_GSBRIDGE_DXC_DIR}/dxil.dll" "$<TARGET_FILE_DIR:${target}>")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${PS2X_GSBRIDGE_PCSX2_SRC}/bin/resources/shaders" "$<TARGET_FILE_DIR:${target}>/resources/shaders"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PS2X_GSBRIDGE_SHADERC_DIR}/bin/shaderc_shared.dll" "$<TARGET_FILE_DIR:${target}>")
endfunction()
ps2x_gsbridge_copy_runtime_files(gsbridge_linkcheck)
ps2x_gsbridge_copy_runtime_files(gsbridge_splitcheck)
