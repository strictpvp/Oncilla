#pragma once

#include "overlay/window_tracker.hpp"

#include <QScreen>
#include <QWidget>

// Puts the overlay window above the game on the current platform
namespace surface {
// Why no overlay is possible here, empty if it is
QString problem(const WindowTracker& tracker);
void prepare(QWidget& window, QScreen* screen);
// Matches WindowTracker::Placement::monitor
QString monitor(const QScreen& screen);
}
