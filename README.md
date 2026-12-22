# Oncilla

External Minecraft client for Linux and Windows. Supports 1.7.10 and 1.8.9.

| Client | Names |
|---|---|
| Vanilla, Badlion Client | Mojang obfuscated |
| Forge | SRG |
| Lunar Client, LabyMod, clients built with MCP | MCP |
| OneClient 1.8.9 (Ornithe) | Calamus |

The name tables are in `src/game/mapping.cpp`. Java 8 and later work, except with ZGC or Shenandoah. Clients that ship their own obfuscated names need an extra table.

Oncilla does not inject code into the game and does not use JNI or JVMTI. It reads the vmStructs tables of the JVM library through libmem to find classes and fields.

## Build

### Linux

Requires CMake, Ninja, a C++20 compiler, Qt 6, LayerShellQt, libxcb and wayland-client. CMake downloads libmem.

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/oncilla
```

### Windows

Builds a single `oncilla.exe` without extra DLLs. Requires CMake, Ninja, llvm-mingw (UCRT) and a static Qt 6.7 or newer. These steps cross-compile on Linux, where the installed Qt must have the same version as the static one. `<toolchain>` is `cmake/llvm_mingw.cmake`, which reads the llvm-mingw folder from `LLVM_MINGW` and the Qt folder from `ONCILLA_QT`.

`cmake/build_small_qt.sh` builds a Qt with only the features Oncilla uses from the qtbase source (tested with 6.12.1). The exe is then about 11 MB. This is needed once:

```sh
cmake/build_small_qt.sh <qtbase source> <toolchain> <qt folder>
```

```sh
cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=<toolchain> -DQT_HOST_PATH=/usr -DCMAKE_PREFIX_PATH=<qt folder>
cmake --build build-windows
```

The prebuilt `qt6-static` package of MSYS2 (clang64) works too and does not have to be compiled, but the exe is about 29 MB. Pass its `qt6-static` folder as `CMAKE_PREFIX_PATH` and the clang64 `lib` folder as `ONCILLA_QT_LIBRARIES`. That folder needs the static libraries of brotli, bzip2, freetype, gettext-runtime, glib2, graphite2, harfbuzz, libb2, libiconv, libpng, openssl, pcre2 and zlib.

## Usage

With several games running, Oncilla asks which one to use. `--pid <PID>` skips the question. Oncilla can also be started several times, for example once per game.

Settings are not saved yet and reset on every start.

## Access

Windows needs no setup. If the game runs as administrator, Oncilla offers to restart as administrator too.

On Linux, if `kernel.yama.ptrace_scope` is 1 or higher, other processes cannot be read by default. Oncilla then asks for access on startup. Use its button or run the command below. Rebuilding removes the access.

```sh
sudo setcap cap_sys_ptrace+ep build/oncilla
```

## Modules

| Module | Behavior |
|---|---|
| AimAssist | Turns the view toward a nearby player until the crosshair is on the hitbox, in whole mouse steps at the sensitivity of the game. Can stay on one target. Ignores walls, invisibility and teams |
| LeftClicker, RightClicker | Sends button events to the game window, so the game and its mods see normal clicks |
| MouseDelayFix | Keeps the head rotation used for hit detection equal to the view (1.8.9) |
| NoClickDelay | Resets the attack delay after a missed swing (1.8.9) |
| AutoTool | Selects the fastest hotbar tool for the block being mined, optionally only while sneaking. Ignores enchantments |
| AntiBot | Hides players from AimAssist and ESP that are missing in the tab list or have an invalid name |
| ESP | Boxes, names, distances and health of players, projected with the camera matrices of the game |
| HUD | ArrayList, watermark, FPS and coordinates, with adjustable position, sorting, size and colors |

## Overlay

| Session | Method |
|---|---|
| Wayland (KWin, wlroots-based) | layer-shell |
| X11 | Override-redirect window, needs a compositor |
| Windows | Topmost window. Exclusive full screen can cover it |

Streamproof (in the HUD settings, on by default) hides the whole overlay, including ESP, from screenshots and recordings. It needs KWin 6.8 or newer, or Windows 10 version 2004 or newer. Elsewhere the overlay stays hidden while it is on.

## Structure

- `src/core`: process memory and HotSpot parsing
- `src/game`: client detection and field mapping
- `src/module`: modules
- `src/overlay`: game window tracking and overlay
- `src/gui`: settings window

Files ending in `_linux` and `_windows` hold the platform-specific parts.
