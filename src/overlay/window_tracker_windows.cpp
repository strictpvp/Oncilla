#include "overlay/window_tracker.hpp"

#include <windows.h>

#include <string_view>
#include <utility>

namespace {
constexpr const wchar_t* LWJGL_CLASS = L"LWJGL";

HWND activeGame(int pid) {
    HWND window = GetForegroundWindow();
    DWORD owner = 0;
    if (!window || pid <= 0 || !GetWindowThreadProcessId(window, &owner) || owner != static_cast<DWORD>(pid)) return nullptr;
    // Launchers that embed the game put the LWJGL window inside a Java frame
    HWND embedded = nullptr;
    EnumChildWindows(window, [](HWND child, LPARAM result) -> BOOL {
        wchar_t name[16]{};
        GetClassNameW(child, name, 16);
        if (std::wstring_view(name) != LWJGL_CLASS) return TRUE;
        *reinterpret_cast<HWND*>(result) = child;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&embedded));
    return embedded ? embedded : window;
}

bool pressed(int key) {
    return GetAsyncKeyState(key) < 0;
}
}

struct WindowTracker::Display {
};

WindowTracker::WindowTracker() = default;

WindowTracker::~WindowTracker() = default;

bool WindowTracker::connected() const {
    return true;
}

bool WindowTracker::composited() const {
    return true;
}

std::array<std::uint8_t, 256> WindowTracker::keys(int pid) const {
    std::array<std::uint8_t, 256> state{};
    if (!activeGame(pid)) return state;
    for (UINT key = 1; key < state.size(); key++) {
        UINT scanCode = key & 0x80 ? 0xe000 | (key & 0x7f) : key;
        UINT virtualKey = MapVirtualKeyW(scanCode, MAPVK_VSC_TO_VK_EX);
        if (virtualKey && pressed(static_cast<int>(virtualKey))) state[key] = 1;
    }
    return state;
}

// Only follows real input, so messages posted by sendButton do not show up here
MouseButtons WindowTracker::buttons(int pid) const {
    if (!activeGame(pid)) return {};
    MouseButtons state{pressed(VK_LBUTTON), pressed(VK_RBUTTON)};
    if (GetSystemMetrics(SM_SWAPBUTTON)) std::swap(state.left, state.right);
    return state;
}

// The game reads this from its message queue exactly like a hardware click
void WindowTracker::sendButton(int pid, MouseButton button, bool down) const {
    HWND window = activeGame(pid);
    POINT cursor{};
    if (!window || !GetCursorPos(&cursor) || !ScreenToClient(window, &cursor)) return;
    bool left = button == MouseButton::Left;
    UINT message = left ? (down ? WM_LBUTTONDOWN : WM_LBUTTONUP) : (down ? WM_RBUTTONDOWN : WM_RBUTTONUP);
    WPARAM keys = down ? (left ? MK_LBUTTON : MK_RBUTTON) : 0;
    PostMessageW(window, message, keys, MAKELPARAM(cursor.x, cursor.y));
}

std::optional<WindowTracker::Placement> WindowTracker::locate(int pid) const {
    HWND window = activeGame(pid);
    RECT client{};
    POINT origin{};
    if (!window || IsIconic(window) || !GetClientRect(window, &client) || !ClientToScreen(window, &origin)) return std::nullopt;
    HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return std::nullopt;
    double width = info.rcMonitor.right - info.rcMonitor.left;
    double height = info.rcMonitor.bottom - info.rcMonitor.top;
    if (width <= 0 || height <= 0 || client.right <= 0 || client.bottom <= 0) return std::nullopt;
    return Placement{
        QString::number(reinterpret_cast<quintptr>(monitor)),
        QRectF((origin.x - info.rcMonitor.left) / width, (origin.y - info.rcMonitor.top) / height, client.right / width, client.bottom / height),
    };
}
