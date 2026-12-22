#pragma once

#include <QString>
#include <QWidget>

#include <functional>

// Gets the right to read the memory of the game on the current platform
namespace permission {
extern const char* const EXPLANATION;
extern const char* const ACTION;

void request(QWidget* parent, std::function<void(bool granted, const QString& error)> done);
// Starts Oncilla again with the new rights after this one has closed
void restart();
}
