cmake_minimum_required(VERSION 3.22)
project(oncilla VERSION 1.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)

find_package(Threads REQUIRED)
if(WIN32)
    include(cmake/static_qt.cmake)
    set(PLATFORM windows)
else()
    find_package(PkgConfig REQUIRED)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets DBus)
    find_package(LayerShellQt REQUIRED)
    pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb xcb-randr xcb-res)
    pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
    set(PLATFORM linux)
endif()

include(FetchContent)
set(LIBMEM_VERSION 5.1.5)
if(MINGW)
    # The CMake config of libmem only knows the MSVC builds on Windows
    FetchContent_Declare(libmem-mingw
        URL "https://github.com/rdbo/libmem/releases/download/${LIBMEM_VERSION}/libmem-${LIBMEM_VERSION}-x86_64-windows-gnu-ucrt-static.tar.gz"
        URL_HASH SHA256=6e8744ecc0b05ceca6a4502f8e642d069db4e9dafb2231efe26ff36feaceb4a8
        DOWNLOAD_EXTRACT_TIMESTAMP ON
    )
    FetchContent_MakeAvailable(libmem-mingw)
    add_library(libmem::libmem STATIC IMPORTED)
    set_target_properties(libmem::libmem PROPERTIES
        IMPORTED_LOCATION "${libmem-mingw_SOURCE_DIR}/lib/release/liblibmem.a"
        INTERFACE_INCLUDE_DIRECTORIES "${libmem-mingw_SOURCE_DIR}/include"
    )
else()
    FetchContent_Declare(libmem-config
        URL "https://raw.githubusercontent.com/rdbo/libmem/config-v1/libmem-config.cmake"
        DOWNLOAD_NO_EXTRACT TRUE
    )
    FetchContent_MakeAvailable(libmem-config)
    list(PREPEND CMAKE_PREFIX_PATH "${libmem-config_SOURCE_DIR}")
    set(LIBMEM_DOWNLOAD_VERSION ${LIBMEM_VERSION})
    find_package(libmem CONFIG REQUIRED)
endif()

add_executable(oncilla WIN32
    src/main.cpp
    src/engine.cpp
    src/core/lifecycle_${PLATFORM}.cpp
    src/core/process.cpp
    src/core/process_${PLATFORM}.cpp
    src/core/hotspot.cpp
    src/game/game.cpp
    src/game/mapping.cpp
    src/module/aim_assist.cpp
    src/module/anti_bot.cpp
    src/module/auto_tool.cpp
    src/module/clicker.cpp
    src/module/esp.cpp
    src/module/hud.cpp
    src/module/modules.cpp
    src/overlay/painter.cpp
    src/overlay/stream_proof_${PLATFORM}.cpp
    src/overlay/surface_${PLATFORM}.cpp
    src/overlay/window_tracker_${PLATFORM}.cpp
    src/overlay/overlay.cpp
    src/gui/permission_${PLATFORM}.cpp
    src/gui/main_window.cpp
    src/gui/hud_preview.cpp
    src/gui/module_page.cpp
    src/gui/theme.cpp
    src/gui/widgets.cpp
)
target_include_directories(oncilla PRIVATE src)
target_compile_definitions(oncilla PRIVATE ONCILLA_VERSION="${PROJECT_VERSION}")
if(NOT MSVC)
    target_compile_options(oncilla PRIVATE -Wall -Wextra)
endif()
target_link_libraries(oncilla PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets libmem::libmem Threads::Threads)
if(WIN32)
    target_sources(oncilla PRIVATE src/core/plugins_windows.cpp)
    target_compile_definitions(oncilla PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _WIN32_WINNT=0x0A00)
    target_link_libraries(oncilla PRIVATE Qt6::QWindowsIntegrationPlugin user32 shell32 ntdll winmm)
    target_link_options(oncilla PRIVATE $<$<BOOL:${MINGW}>:-static> $<$<AND:$<BOOL:${MINGW}>,$<NOT:$<CONFIG:Debug>>>:-s>)
else()
    target_link_libraries(oncilla PRIVATE Qt6::DBus LayerShellQt::Interface PkgConfig::XCB PkgConfig::WAYLAND)
endif()

if(NOT WIN32)
    install(TARGETS oncilla RUNTIME DESTINATION bin)
endif()
