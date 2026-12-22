#include "overlay/surface.hpp"

#include <QGuiApplication>

#include <windows.h>

QString surface::problem(const WindowTracker&) {
    return {};
}

QString surface::monitor(const QScreen& screen) {
    auto* native = screen.nativeInterface<QNativeInterface::QWindowsScreen>();
    return native ? QString::number(reinterpret_cast<quintptr>(native->handle())) : QString();
}

void surface::prepare(QWidget& window, QScreen* screen) {
    window.setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus | Qt::NoDropShadowWindowHint);
    window.setGeometry(screen->geometry());
    window.setScreen(screen);
}
