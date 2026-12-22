#include "overlay/painter.hpp"
#include "gui/theme.hpp"

#include <QPainterPath>
#include <QStringList>

#include <algorithm>
#include <tuple>

void paintEsp(QPainter& painter, const QRectF& game, const EspFrame& frame, int textSize) {
    QFont font = theme::font(textSize, QFont::DemiBold);
    painter.setFont(font);
    QFontMetricsF metrics(font);
    QColor color = QColor::fromRgb(frame.color);

    for (const EspFrame::Box& box : frame.boxes) {
        QRectF area(QPointF(game.left() + box.left * game.width(), game.top() + box.top * game.height()), QPointF(game.left() + box.right * game.width(), game.top() + box.bottom * game.height()));
        QPainterPath path;
        if (frame.corners) {
            double length = std::min(area.width(), area.height()) / 4;
            for (const auto& [corner, x, y] : {std::tuple(area.topLeft(), 1, 1), std::tuple(area.topRight(), -1, 1), std::tuple(area.bottomLeft(), 1, -1), std::tuple(area.bottomRight(), -1, -1)}) {
                path.moveTo(corner + QPointF(x * length, 0));
                path.lineTo(corner);
                path.lineTo(corner + QPointF(0, y * length));
            }
        } else {
            path.addRect(area);
        }
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0, 160), frame.width + 2));
        painter.drawPath(path);
        painter.setPen(QPen(color, frame.width));
        painter.drawPath(path);

        if (box.health >= 0) {
            QRectF bar(area.left() - frame.width - 6, area.top(), 3, area.height());
            painter.fillRect(bar.adjusted(-1, -1, 1, 1), QColor(0, 0, 0, 160));
            bar.setTop(bar.bottom() - bar.height() * box.health);
            painter.fillRect(bar, QColor::fromHsvF(static_cast<float>(box.health) / 3, 0.85F, 0.95F));
        }

        QString label = QString::fromStdString(box.label);
        QPointF position(area.center().x() - metrics.horizontalAdvance(label) / 2, area.top() - 5);
        painter.setPen(QColor(0, 0, 0, 200));
        painter.drawText(position + QPointF(1, 1), label);
        painter.setPen(Qt::white);
        painter.drawText(position, label);
    }
}

std::vector<QRectF> paintHud(QPainter& painter, const QRectF& game, const HudFrame& frame, int textSize) {
    QFont font = theme::font(std::max(6, qRound(textSize * frame.scale)), QFont::DemiBold);
    painter.setFont(font);
    QFontMetricsF metrics(font);
    double padding = font.pixelSize() / 3.0;

    std::vector<QRectF> areas;
    for (const HudElement& element : frame.elements) {
        QStringList lines;
        double width = 0;
        for (const std::string& line : element.lines) {
            lines << QString::fromStdString(line);
            width = std::max(width, metrics.horizontalAdvance(lines.back()));
        }
        if (element.byLength) {
            std::ranges::stable_sort(lines, std::ranges::greater(), [&](const QString& line) {
                return metrics.horizontalAdvance(line);
            });
        }
        // The first entry stays closest to the screen edge
        if (element.reversed) std::ranges::reverse(lines);
        QSizeF size(width + 2 * padding, lines.size() * metrics.lineSpacing() + 2 * padding);
        QRectF area(QPointF(game.left() + element.x * (game.width() - size.width()), game.top() + element.y * (game.height() - size.height())), size);
        areas.push_back(area);

        if (frame.background) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, 130));
            painter.drawRoundedRect(area, padding / 2, padding / 2);
        }
        double y = area.top() + padding + metrics.ascent();
        for (const QString& line : lines) {
            double slack = width - metrics.horizontalAdvance(line);
            double x = area.left() + padding + slack * (element.x < 0.34 ? 0 : element.x > 0.66 ? 1 : 0.5);
            if (frame.shadow) {
                painter.setPen(QColor(0, 0, 0, 180));
                painter.drawText(QPointF(x + 1, y + 1), line);
            }
            painter.setPen(QColor::fromRgb(element.color));
            painter.drawText(QPointF(x, y), line);
            y += metrics.lineSpacing();
        }
    }
    return areas;
}
