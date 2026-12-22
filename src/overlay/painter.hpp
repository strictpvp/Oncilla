#pragma once

#include "module/hud.hpp"

#include <QPainter>
#include <QRectF>

#include <vector>

void paintEsp(QPainter& painter, const QRectF& game, const EspFrame& frame, int textSize);
std::vector<QRectF> paintHud(QPainter& painter, const QRectF& game, const HudFrame& frame, int textSize);
