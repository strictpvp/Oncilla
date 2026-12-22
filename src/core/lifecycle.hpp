#pragma once

#include <QWidget>

namespace lifecycle {
// Makes short sleeps accurate enough for the modules
void prepareTimers();
// Closes the window normally when the process is asked to stop, so all changes to the game are undone
void closeOnSignal(QWidget& window);
}
