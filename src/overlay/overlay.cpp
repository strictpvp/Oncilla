#include "overlay/overlay.hpp"
#include "overlay/painter.hpp"
#include "overlay/surface.hpp"

#include <QGuiApplication>
#include <QPainter>

OverlayWindow::OverlayWindow(QScreen* screen) {
    setWindowTitle("Oncilla Overlay");
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    surface::prepare(*this, screen);
}

void OverlayWindow::present(const QRectF& nextArea, const OverlayFrame& nextFrame) {
    if (area == nextArea && frame == nextFrame) return;
    area = nextArea;
    frame = nextFrame;
    update();
}

void OverlayWindow::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QRectF game(area.x() * width(), area.y() * height(), area.width() * width(), area.height() * height());
    painter.setClipRect(game);
    int textSize = qBound(12, qRound(game.height() / 45), 28);
    paintEsp(painter, game, frame.esp, textSize * 3 / 4);
    paintHud(painter, game, frame.hud, textSize);
}

Overlay::Overlay(Engine& engine) : engine(engine), reason(surface::problem(tracker)) {
    if (!reason.isEmpty()) return;
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, &Overlay::update);
    timer.start(8);
}

void Overlay::update() {
    auto frame = engine.overlay();
    // Rather draw nothing than show up in a recording that is meant to be clean
    bool blocked = !streamProof.set(frame.streamproof);
    if (window && !streamProof.cover(*window)) blocked = true;
    if (blocked != hidden) {
        hidden = blocked;
        emit problemChanged(hidden ? QString("Streamproof needs %1. The overlay stays hidden until it is turned off.").arg(StreamProof::REQUIREMENT) : QString());
    }
    auto placement = frame.pid == 0 || hidden ? std::nullopt : tracker.locate(frame.pid);
    if (!placement) {
        window.reset();
        return;
    }

    QScreen* target = nullptr;
    const auto screens = QGuiApplication::screens();
    for (QScreen* candidate : screens) {
        if (surface::monitor(*candidate) == placement->monitor || screens.size() == 1) target = candidate;
    }
    if (!target) {
        window.reset();
        return;
    }
    if (!window || screen != target) {
        screen = target;
        window = std::make_unique<OverlayWindow>(target);
        if (!streamProof.cover(*window)) return;
        window->show();
    }
    if (window->geometry() != target->geometry()) window->setGeometry(target->geometry());
    window->present(placement->area, frame);
}
