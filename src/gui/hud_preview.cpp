#include "gui/hud_preview.hpp"
#include "gui/theme.hpp"
#include "overlay/painter.hpp"

#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

namespace {
constexpr int TEXT_SIZE = 9;

double snap(double position) {
    for (double line : {0.0, 0.5, 1.0}) {
        if (std::abs(position - line) < 0.025) return line;
    }
    return std::clamp(position, 0.0, 1.0);
}
}

HudPreview::HudPreview(Engine& engine) : engine(engine) {
    setFixedSize(368, 207);
    setCursor(Qt::OpenHandCursor);
}

HudFrame HudPreview::frame() const {
    return engine.withModules([](auto& modules) {
        for (const auto& module : modules) {
            if (auto* hud = dynamic_cast<const Hud*>(module.get())) {
                return hud->frame({"FPS 240", "XYZ 120.5 64.0 -38.2 N", {"AimAssist", "ESP", "LeftClicker 9-13"}});
            }
        }
        return HudFrame{};
    });
}

void HudPreview::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(theme::BORDER, 1));
    painter.setBrush(QColor(0x1a, 0x1a, 0x1a));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    painter.setPen(QPen(theme::INACTIVE, 1));
    QPointF center = QRectF(rect()).center();
    painter.drawLine(center - QPointF(5, 0), center + QPointF(5, 0));
    painter.drawLine(center - QPointF(0, 5), center + QPointF(0, 5));

    HudFrame current = frame();
    areas = paintHud(painter, QRectF(rect()).adjusted(2, 2, -2, -2), current, TEXT_SIZE);
    for (std::size_t i = 0; i < areas.size(); i++) {
        painter.setPen(QPen(current.elements[i].id == dragged ? theme::ACCENT : theme::HOVER, 1, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(areas[i]);
    }
}

void HudPreview::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    HudFrame current = frame();
    for (std::size_t i = std::min(areas.size(), current.elements.size()); i-- > 0;) {
        if (!areas[i].contains(event->position())) continue;
        dragged = current.elements[i].id;
        draggedSize = areas[i].size();
        grip = event->position() - areas[i].topLeft();
        setCursor(Qt::ClosedHandCursor);
        update();
        return;
    }
}

void HudPreview::mouseMoveEvent(QMouseEvent* event) {
    if (dragged.empty()) return;
    QPointF corner = event->position() - grip - QPointF(2, 2);
    double x = snap(corner.x() / std::max(1.0, width() - 4 - draggedSize.width()));
    double y = snap(corner.y() / std::max(1.0, height() - 4 - draggedSize.height()));
    engine.withModules([&](auto& modules) {
        for (auto& module : modules) {
            if (dynamic_cast<Hud*>(module.get())) module->setting(dragged).assign(x, y);
        }
    });
    update();
    emit moved();
}

void HudPreview::mouseReleaseEvent(QMouseEvent*) {
    dragged.clear();
    setCursor(Qt::OpenHandCursor);
    update();
}
