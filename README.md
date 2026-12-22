# Oncilla

External Minecraft client for **1.7.10** and **1.8.9**, on Windows and Linux.

Oncilla runs as its own program next to the game. It does not inject code and does not use JNI or JVMTI. It finds classes and fields by reading the JVM's own structure tables through [libmem](https://github.com/rdbo/libmem).

![Oncilla settings window](docs/screenshot.png)

> Most multiplayer servers forbid clients like this and may ban you. Use it only where it is allowed.

## Download

Get the newest build from the [latest pre-release](../../releases/tag/latest). It is built automatically from the main branch.

| System | File | Needs |
|---|---|---|
| Windows 10 / 11 (64-bit) | `oncilla.exe` | Nothing else. The file is not signed, so Windows may show a warning |
| Linux (x86_64) | `oncilla` | Qt 6 and layer-shell-qt from a current distribution, such as Arch |

On Linux, make the file executable first: `chmod +x oncilla`

## Usage

1. Start Minecraft, then Oncilla, in any order.
2. Wait until the bottom left shows the client and "Connected".
3. Turn modules on with their switch, or click **No key** to set a toggle key.
4. Close the window to detach. Oncilla then releases held buttons and restores the hotbar slot.

With several games running, Oncilla asks which one to use. You can also start it once per game, or pick a game with `--pid <PID>`.

Settings are not saved and reset on every start.

## Modules

| Module | What it does |
|---|---|
| AimAssist | Turns the view toward a nearby player until the crosshair is on the hitbox. Can stay on one target. Ignores walls, invisibility and teams |
| LeftClicker, RightClicker | Click at a varying speed through normal button events |
| MouseDelayFix | Hits land where you look, without the one-tick lag (1.8.9 only) |
| NoClickDelay | Removes the attack delay after a missed swing (1.8.9 only) |
| AutoTool | Selects the fastest hotbar tool for the block you mine. Ignores enchantments |
| AntiBot | Keeps AimAssist and ESP from picking up fake players |
| ESP | Boxes, names, distances and health of players, also through walls |
| HUD | ArrayList, watermark, FPS and coordinates, with adjustable position, size and colors |

## Supported clients

| Client | Names used by the game |
|---|---|
| Vanilla, Badlion Client | Mojang obfuscated |
| Forge | SRG |
| Lunar Client, LabyMod, clients built with MCP | MCP |
| OneClient 1.8.9 (Ornithe) | Calamus |

Java 8 and later work, except with ZGC or Shenandoah. Clients with their own obfuscated names need an extra table in `src/game/mapping.cpp`.

## Permissions

**Windows:** none. If the game runs as administrator, Oncilla offers to restart as administrator too.

**Linux:** if `kernel.yama.ptrace_scope` is 1 or higher, programs cannot read each other's memory. Oncilla then shows a button that grants the access. The same by hand:

```sh
sudo setcap cap_sys_ptrace+ep oncilla
```

A new download or build needs it again.

## Overlay

| Session | Notes |
|---|---|
| Windows | Exclusive full screen can cover it. Use windowed or borderless mode |
| Wayland | KWin and wlroots-based compositors |
| X11 | Needs a compositor |

**Streamproof** hides the HUD and ESP from screenshots and recordings. It is on by default and needs Windows 10 version 2004 or newer, or KWin 6.8 or newer. On other systems the overlay stays hidden until you turn Streamproof off in the HUD settings.

## Building

### Linux

Requires CMake, Ninja, a C++20 compiler, Qt 6, LayerShellQt, libxcb and wayland-client. CMake downloads libmem.

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/oncilla
```

### Windows

The exe is cross-compiled on Linux with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (UCRT) and a static Qt. The Qt installed on Linux must have the same version as the static one. The [workflow](.github/workflows/build.yml) shows the complete setup.

```sh
export LLVM_MINGW=<llvm-mingw folder>
export ONCILLA_QT=<target folder for Qt>

# Once: builds Qt with only the features Oncilla uses (tested with 6.12.1)
cmake/build_small_qt.sh <qtbase source> cmake/llvm_mingw.cmake "$ONCILLA_QT"

cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/llvm_mingw.cmake" \
    -DQT_HOST_PATH=/usr -DCMAKE_PREFIX_PATH="$ONCILLA_QT"
cmake --build build-windows
```

<details>
<summary>Using the prebuilt Qt of MSYS2 instead</summary>

The `qt6-static` package (clang64) works without compiling Qt, but the exe grows from 11 to 29 MB. Set `ONCILLA_QT` to its `qt6-static` folder and add `-DONCILLA_QT_LIBRARIES=<clang64>/lib`. That folder needs the static libraries of brotli, bzip2, freetype, gettext-runtime, glib2, graphite2, harfbuzz, libb2, libiconv, libpng, openssl, pcre2 and zlib.

</details>

## Source layout

| Folder | Content |
|---|---|
| `src/core` | Process memory and HotSpot parsing |
| `src/game` | Client detection and field mapping |
| `src/module` | Modules |
| `src/overlay` | Game window tracking and overlay |
| `src/gui` | Settings window |

Files ending in `_linux` and `_windows` hold the platform-specific parts.
