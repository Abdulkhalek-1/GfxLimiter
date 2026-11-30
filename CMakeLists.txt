cmake_minimum_required(VERSION 3.21)

project(GfxLimiter
    VERSION 1.4.0
    DESCRIPTION "GTA V Legacy runtime graphics limiter (ScriptHookV .asi plugin)"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(GFXL_AUTHOR "abdulkhalek")

option(GFXL_BUILD_PLUGIN "Build the Windows x64 .asi plugin" ${WIN32})
option(GFXL_BUILD_TESTS  "Build the platform-independent offline tests" ON)

include(FetchContent)

# ---------------------------------------------------------------------------
# Dependencies (pinned, hash-verified). To build offline, point
# FETCHCONTENT_SOURCE_DIR_IMGUI / FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON at
# already-extracted copies.
# ---------------------------------------------------------------------------
FetchContent_Declare(nlohmann_json
    URL      https://github.com/nlohmann/json/releases/download/v3.12.0/include.zip
    URL_HASH SHA256=b8cb0ef2dd7f57f18933997c9934bb1fa962594f701cd5a8d3c2c80541559372
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(nlohmann_json)  # archive has no CMakeLists: populate only
add_library(gfxl_json INTERFACE)
target_include_directories(gfxl_json SYSTEM INTERFACE ${nlohmann_json_SOURCE_DIR}/single_include)

# ---------------------------------------------------------------------------
# Platform-independent core: setting metadata, state model, validation,
# config/profile persistence, settings.xml editing, logging.
# ---------------------------------------------------------------------------
add_library(gfxl_core STATIC
    src/graphics/graphics_setting.cpp
    src/graphics/settings_catalog.cpp
    src/graphics/model_groups.cpp
    src/graphics/graphics_manager.cpp
    src/graphics/settings_xml.cpp
    src/config/config_manager.cpp
    src/profiles/profile_manager.cpp
    src/utils/logger.cpp)
target_include_directories(gfxl_core PUBLIC src)
target_link_libraries(gfxl_core PUBLIC gfxl_json)
if(MSVC)
    target_compile_options(gfxl_core PRIVATE /W4 /permissive- /utf-8 /EHsc)
else()
    target_compile_options(gfxl_core PRIVATE -Wall -Wextra)
endif()

# ---------------------------------------------------------------------------
# The .asi plugin
# ---------------------------------------------------------------------------
if(GFXL_BUILD_PLUGIN)
    if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "The plugin must be built for Windows x64 (MSVC, or MinGW-w64 via cmake/toolchain-mingw-w64.cmake).")
    endif()

    FetchContent_Declare(imgui
        URL      https://github.com/ocornut/imgui/archive/refs/tags/v1.93.0.tar.gz
        URL_HASH SHA256=f7bf6bc76e5d79d40d751096663e6c5d18daf08129dd52e7f7b09e4251c8eeee
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(imgui)  # archive has no CMakeLists: populate only

    add_library(gfxl_imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp)
    target_include_directories(gfxl_imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
    target_compile_definitions(gfxl_imgui PUBLIC IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS)
    target_link_libraries(gfxl_imgui PUBLIC d3d11 d3dcompiler dxgi dwmapi)

    # ScriptHookV import library. The SDK's ScriptHookV.lib may not be
    # redistributed, so it is generated from the list of exported symbol
    # names (identical to what ScriptHookV.lib contains).
    set(SHV_IMPLIB_DIR ${CMAKE_CURRENT_BINARY_DIR}/shv)
    file(MAKE_DIRECTORY ${SHV_IMPLIB_DIR})
    if(MSVC)
        set(SHV_IMPLIB ${SHV_IMPLIB_DIR}/ScriptHookV.lib)
        add_custom_command(OUTPUT ${SHV_IMPLIB}
            COMMAND ${CMAKE_AR} /NOLOGO /MACHINE:X64 /NAME:ScriptHookV.dll
                    /DEF:${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScriptHookV.msvc.def /OUT:${SHV_IMPLIB}
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScriptHookV.msvc.def
            COMMENT "Generating ScriptHookV import library (MSVC)")
    else()
        find_program(GFXL_DLLTOOL NAMES ${CMAKE_DLLTOOL} x86_64-w64-mingw32-dlltool dlltool REQUIRED)
        set(SHV_IMPLIB ${SHV_IMPLIB_DIR}/libScriptHookV.a)
        add_custom_command(OUTPUT ${SHV_IMPLIB}
            COMMAND ${GFXL_DLLTOOL} -m i386:x86-64 -d ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScriptHookV.mingw.def -l ${SHV_IMPLIB}
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScriptHookV.mingw.def
            COMMENT "Generating ScriptHookV import library (MinGW, aliased MSVC names)")
    endif()
    add_custom_target(gfxl_shv_implib DEPENDS ${SHV_IMPLIB})

    # Windows version resource (file Properties -> Details).
    enable_language(RC)
    configure_file(src/version.rc.in ${CMAKE_CURRENT_BINARY_DIR}/version.rc @ONLY)

    add_library(GfxLimiter SHARED
        ${CMAKE_CURRENT_BINARY_DIR}/version.rc
        src/main.cpp
        src/shv/shv.cpp
        src/mod/mod.cpp
        src/mod/game_info.cpp
        src/graphics/runtime_controller.cpp
        src/ui/ui_manager.cpp
        src/ui/menu.cpp
        src/utils/paths.cpp)
    add_dependencies(GfxLimiter gfxl_shv_implib)
    set_target_properties(GfxLimiter PROPERTIES PREFIX "" SUFFIX ".asi" OUTPUT_NAME "GfxLimiter")
    target_compile_definitions(GfxLimiter PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00
        GFXL_VERSION="${PROJECT_VERSION}" GFXL_AUTHOR="${GFXL_AUTHOR}")
    target_link_libraries(GfxLimiter PRIVATE gfxl_core gfxl_imgui ${SHV_IMPLIB} version shell32 ole32)

    if(MSVC)
        target_compile_options(GfxLimiter PRIVATE /W4 /permissive- /utf-8 /EHsc)
        # Static CRT: the .asi depends only on system DLLs and ScriptHookV.dll.
        set_property(TARGET GfxLimiter gfxl_core gfxl_imgui PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    else()
        target_compile_options(GfxLimiter PRIVATE -Wall -Wextra)
        target_link_options(GfxLimiter PRIVATE -static -static-libgcc -static-libstdc++ -Wl,--no-undefined -Wl,--exclude-all-symbols $<$<CONFIG:Release>:-s>)
    endif()

    # Install layout = what goes into the GTA V folder.
    install(TARGETS GfxLimiter RUNTIME DESTINATION . LIBRARY DESTINATION .)
    install(DIRECTORY dist/GfxLimiter DESTINATION .)
endif()

if(GFXL_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_executable(gfxl_tests tests/test_main.cpp)
    target_link_libraries(gfxl_tests PRIVATE gfxl_core)
    add_test(NAME gfxl_tests COMMAND gfxl_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/data)
endif()
