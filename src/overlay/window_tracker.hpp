#pragma once

#include <QRectF>
#include <QString>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

enum class MouseButton {
    Left,
    Right,
};

struct MouseButtons {
    bool left = false;
    bool right = false;

    bool operator[](MouseButton button) const {
        return button == MouseButton::Left ? left : right;
    }
};

class WindowTracker {
public:
    struct Placement {
        QString monitor;
        // Relative to the monitor, from 0 to 1
        QRectF area;

        bool operator==(const Placement&) const = default;
    };

    WindowTracker();
    ~WindowTracker();
    WindowTracker(const WindowTracker&) = delete;
    WindowTracker& operator=(const WindowTracker&) = delete;

    bool connected() const;
    bool composited() const;

    std::array<std::uint8_t, 256> keys(int pid) const;
    MouseButtons buttons(int pid) const;
    void sendButton(int pid, MouseButton button, bool down) const;

    std::optional<Placement> locate(int pid) const;

private:
    struct Display;
    std::unique_ptr<Display> display;
};
