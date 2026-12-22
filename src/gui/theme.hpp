#pragma once

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QLabel>

namespace theme {
inline const QColor BACKGROUND{0x00, 0x00, 0x00};
inline const QColor PANEL{0x0f, 0x0f, 0x0f};
inline const QColor RAISED{0x24, 0x24, 0x24};
inline const QColor HOVER{0x33, 0x33, 0x33};
inline const QColor BORDER{0x26, 0x26, 0x26};
inline const QColor INACTIVE{0x5c, 0x5c, 0x5c};
inline const QColor TEXT{0xf5, 0xf5, 0xf5};
inline const QColor MUTED{0x9a, 0x9a, 0x9a};
inline const QColor ACCENT{0xff, 0x7a, 0x1a};
inline const QColor GOOD{0x4c, 0xc3, 0x6b};
inline const QColor BAD{0xff, 0x5a, 0x4f};

void apply(QApplication& application);
QFont font(int pixels, QFont::Weight weight = QFont::Normal);
QLabel* mutedLabel(const QString& text);
QColor blend(const QColor& from, const QColor& to, double amount);
}
