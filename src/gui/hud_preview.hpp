#pragma once

#include "engine.hpp"

#include <QWidget>

class HudPreview : public QWidget {
    Q_OBJECT

public:
    explicit HudPreview(Engine& engine);

signals:
    void moved();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    HudFrame frame() const;

    Engine& engine;
    std::vector<QRectF> areas;
    std::string dragged;
    QSizeF draggedSize;
    QPointF grip;
};
