#pragma once

#include "engine.hpp"
#include "overlay/stream_proof.hpp"
#include "overlay/window_tracker.hpp"

#include <QObject>
#include <QPointer>
#include <QScreen>
#include <QTimer>
#include <QWidget>

#include <memory>

class OverlayWindow : public QWidget {
public:
    OverlayWindow(QScreen* screen);

    void present(const QRectF& area, const OverlayFrame& frame);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QRectF area;
    OverlayFrame frame;
};

class Overlay : public QObject {
    Q_OBJECT

public:
    explicit Overlay(Engine& engine);

    QString unavailableReason() const {
        return reason;
    }

signals:
    void problemChanged(const QString& problem);

private:
    void update();

    Engine& engine;
    WindowTracker tracker;
    QString reason;
    QTimer timer;
    QPointer<QScreen> screen;
    std::unique_ptr<OverlayWindow> window;
    StreamProof streamProof;
    bool hidden = false;
};
