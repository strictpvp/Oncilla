#include "gui/widgets.hpp"
#include "core/keys.hpp"
#include "gui/theme.hpp"

#include <QColorDialog>
#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>

#include <algorithm>
#include <cmath>

namespace {
constexpr double HANDLE_RADIUS = 6;
constexpr double TRACK_Y = 31;

QString keyLabel(const QKeyEvent& event) {
    switch (event.key()) {
        case Qt::Key_Shift: return "Shift";
        case Qt::Key_Control: return "Ctrl";
        case Qt::Key_Alt: return "Alt";
        default: return QKeySequence(event.key()).toString();
    }
}

void drawFocus(QPainter& painter, const QRectF& area, double radius) {
    painter.setPen(QPen(theme::ACCENT, 1.5));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(area.adjusted(0.75, 0.75, -0.75, -0.75), radius, radius);
}
}

Switch::Switch(const QString& accessibleName, QSize size) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(size);
    setFocusPolicy(Qt::TabFocus);
    setAccessibleName(accessibleName);
    animation.setDuration(130);
    animation.setEasingCurve(QEasingCurve::OutCubic);
    animation.setStartValue(0.0);
    animation.setEndValue(1.0);
    connect(&animation, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    connect(this, &QAbstractButton::toggled, this, [this](bool checked) {
        animation.setDirection(checked ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);
        if (animation.state() != QAbstractAnimation::Running) animation.start();
    });
}

void Switch::sync(bool checked) {
    if (isChecked() == checked) return;
    {
        QSignalBlocker blocker(this);
        setChecked(checked);
    }
    animation.stop();
    update();
}

void Switch::paintEvent(QPaintEvent*) {
    bool running = animation.state() == QAbstractAnimation::Running;
    double amount = running ? animation.currentValue().toDouble() : isChecked();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    QRectF area = QRectF(rect()).adjusted(1, 1, -1, -1);
    double radius = area.height() / 2;
    painter.setBrush(theme::blend(underMouse() ? theme::HOVER : theme::RAISED, theme::ACCENT, amount));
    painter.drawRoundedRect(area, radius, radius);
    double travel = area.width() - area.height();
    painter.setBrush(theme::blend(theme::MUTED, Qt::white, amount));
    painter.drawEllipse(QPointF(area.left() + radius + travel * amount, area.center().y()), radius - 3, radius - 3);
    if (hasFocus()) {
        painter.setPen(QPen(theme::TEXT, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(area, radius, radius);
    }
}

ValueSlider::ValueSlider(const QString& label, int steps, int lower, int upper, bool range) : label(label), steps(std::max(steps, 1)), range(range), lower(lower), upper(upper) {
    setFixedHeight(42);
    setAccessibleName(label);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
}

void ValueSlider::setFormat(double nextMinimum, double nextStep, const QString& nextUnit) {
    minimum = nextMinimum;
    step = nextStep;
    unit = nextUnit;
    update();
}

QString ValueSlider::text() const {
    auto number = [this](int position) {
        return QString::number(minimum + position * step, 'f', step < 1 ? 1 : 0);
    };
    QString value = number(lower);
    if (range && upper != lower) value += " – " + number(upper);
    bool attached = unit == "%" || unit == "°";
    return unit.isEmpty() ? value : value + (attached ? "" : " ") + unit;
}

QRectF ValueSlider::track() const {
    return {HANDLE_RADIUS, TRACK_Y - 2, width() - 2 * HANDLE_RADIUS, 4};
}

double ValueSlider::handle(int position) const {
    return track().left() + track().width() * position / steps;
}

int ValueSlider::positionAt(double x) const {
    return std::clamp(qRound((x - track().left()) / track().width() * steps), 0, steps);
}

void ValueSlider::move(int position) {
    position = std::clamp(position, 0, steps);
    int nextLower = lower;
    int nextUpper = upper;
    (movingUpper ? nextUpper : nextLower) = position;
    if (range && nextLower > nextUpper) {
        std::swap(nextLower, nextUpper);
        movingUpper = !movingUpper;
    }
    if (nextLower == lower && nextUpper == upper) return;
    lower = nextLower;
    upper = nextUpper;
    update();
    emit changed(lower, upper);
}

void ValueSlider::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    QRectF line = track();
    painter.setBrush(theme::RAISED);
    painter.drawRoundedRect(line, 2, 2);
    double start = range ? handle(lower) : line.left();
    double end = handle(range ? upper : lower);
    painter.setBrush(theme::ACCENT);
    painter.drawRoundedRect(QRectF(start, line.top(), end - start, line.height()), 2, 2);

    auto drawHandle = [&](int position, bool active) {
        painter.setPen(QPen(hasFocus() && active ? theme::ACCENT : theme::PANEL, 2));
        painter.setBrush(theme::TEXT);
        painter.drawEllipse(QPointF(handle(position), line.center().y()), HANDLE_RADIUS, HANDLE_RADIUS);
    };
    drawHandle(lower, !movingUpper);
    if (range) drawHandle(upper, movingUpper);

    QRectF header(0, 0, width(), 22);
    painter.setFont(theme::font(13));
    painter.setPen(theme::MUTED);
    painter.drawText(header, Qt::AlignLeft | Qt::AlignVCenter, label);
    painter.setFont(theme::font(13, QFont::DemiBold));
    painter.setPen(theme::TEXT);
    painter.drawText(header, Qt::AlignRight | Qt::AlignVCenter, text());
}

void ValueSlider::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    double x = event->position().x();
    if (range) {
        double toLower = std::abs(x - handle(lower));
        double toUpper = std::abs(x - handle(upper));
        movingUpper = toUpper < toLower || (toUpper == toLower && x > handle(upper));
    }
    move(positionAt(x));
    update();
}

void ValueSlider::mouseMoveEvent(QMouseEvent* event) {
    if (event->buttons() & Qt::LeftButton) move(positionAt(event->position().x()));
}

void ValueSlider::keyPressEvent(QKeyEvent* event) {
    int current = movingUpper ? upper : lower;
    switch (event->key()) {
        case Qt::Key_Left:
        case Qt::Key_Down:
            move(current - 1);
            break;
        case Qt::Key_Right:
        case Qt::Key_Up:
            move(current + 1);
            break;
        case Qt::Key_Space:
            if (range) movingUpper = !movingUpper;
            update();
            break;
        default:
            QWidget::keyPressEvent(event);
    }
}

void ValueSlider::wheelEvent(QWheelEvent* event) {
    event->ignore();
}

Segments::Segments(const QStringList& options, int current) : options(options), current(current) {
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(28);
}

std::vector<QRectF> Segments::areas() const {
    QFontMetricsF metrics(theme::font(12, QFont::DemiBold));
    std::vector<double> widths;
    double total = 0;
    for (const QString& option : options) {
        widths.push_back(metrics.horizontalAdvance(option) + 20);
        total += widths.back();
    }
    std::vector<QRectF> areas;
    double x = 0;
    for (double width : widths) {
        double share = width / total * this->width();
        areas.emplace_back(x, 0, share, height());
        x += share;
    }
    return areas;
}

void Segments::select(int index) {
    if (index < 0 || index >= options.size() || index == current) return;
    current = index;
    update();
    emit changed(index);
}

void Segments::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme::RAISED);
    painter.drawRoundedRect(rect(), 6, 6);
    painter.setFont(theme::font(12, QFont::DemiBold));
    auto areas = this->areas();
    for (int i = 0; i < options.size(); i++) {
        const QRectF& area = areas[i];
        if (i == current) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(theme::ACCENT);
            painter.drawRoundedRect(area.adjusted(2, 2, -2, -2), 5, 5);
        }
        painter.setPen(i == current ? theme::BACKGROUND : theme::MUTED);
        painter.drawText(area, Qt::AlignCenter, options[i]);
    }
    if (hasFocus()) drawFocus(painter, rect(), 6);
}

void Segments::mousePressEvent(QMouseEvent* event) {
    auto areas = this->areas();
    for (std::size_t i = 0; i < areas.size(); i++) {
        if (areas[i].contains(event->position())) select(static_cast<int>(i));
    }
}

void Segments::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Left) {
        select(current - 1);
    } else if (event->key() == Qt::Key_Right) {
        select(current + 1);
    } else {
        QWidget::keyPressEvent(event);
    }
}

KeyButton::KeyButton(const QString& name) : name(name) {
    setCursor(Qt::PointingHandCursor);
    setFixedSize(76, 24);
    setFocusPolicy(Qt::TabFocus);
    setToolTip("Click, then press a key. Esc removes the binding.");
    finish();
    connect(this, &QPushButton::clicked, this, [this] {
        capturing = true;
        setText("Press key");
        setFocus();
    });
}

void KeyButton::finish() {
    capturing = false;
    clearFocus();
    setText(name.isEmpty() ? "No key" : name);
}

bool KeyButton::event(QEvent* event) {
    if (capturing && event->type() == QEvent::ShortcutOverride) {
        event->accept();
        return true;
    }
    if (!capturing || event->type() != QEvent::KeyPress) return QPushButton::event(event);
    auto* key = static_cast<QKeyEvent*>(event);
    int code = key->key() == Qt::Key_Escape ? 0 : lwjglKeyFromEvent(key->nativeScanCode());
    if (code || key->key() == Qt::Key_Escape) {
        name = code ? keyLabel(*key) : QString();
        finish();
        emit picked(code, name);
    }
    return true;
}

void KeyButton::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(capturing ? theme::ACCENT : theme::BORDER, 1));
    painter.setBrush(underMouse() ? theme::RAISED : theme::PANEL);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
    painter.setFont(theme::font(12, QFont::Medium));
    painter.setPen(capturing ? theme::ACCENT : name.isEmpty() ? theme::MUTED : theme::TEXT);
    painter.drawText(rect(), Qt::AlignCenter, text());
    if (hasFocus() && !capturing) drawFocus(painter, rect(), 5);
}

void KeyButton::focusOutEvent(QFocusEvent* event) {
    QPushButton::focusOutEvent(event);
    if (capturing) finish();
}

ColorButton::ColorButton(const QString& label, const QColor& color) : color(color) {
    setText(label);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(30);
    setFocusPolicy(Qt::TabFocus);
    connect(this, &QAbstractButton::clicked, this, [this] {
        QColor next = QColorDialog::getColor(this->color, window(), text(), QColorDialog::DontUseNativeDialog);
        if (!next.isValid()) return;
        this->color = next;
        update();
        emit picked(next);
    });
}

void ColorButton::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setFont(theme::font(13));
    painter.setPen(theme::MUTED);
    painter.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, text());
    painter.setPen(theme::TEXT);
    painter.drawText(rect().adjusted(0, 0, -38, 0), Qt::AlignRight | Qt::AlignVCenter, color.name());
    QRectF swatch(width() - 30, (height() - 18) / 2.0, 30, 18);
    painter.setPen(QPen(hasFocus() || underMouse() ? theme::TEXT : theme::HOVER, 1));
    painter.setBrush(color);
    painter.drawRoundedRect(swatch.adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
}

MenuItem::MenuItem(const QString& name) {
    setText(name);
    setCheckable(true);
    setAutoExclusive(true);
    connect(this, &QAbstractButton::pressed, this, [this] {
        setChecked(true);
    });
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(36);
    setFocusPolicy(Qt::TabFocus);
}

void MenuItem::setActive(bool next) {
    active = next;
    setAccessibleDescription(active ? "On" : "Off");
    update();
}

void MenuItem::setKey(const QString& name) {
    key = name;
    update();
}

void MenuItem::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    if (isChecked() || underMouse()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(isChecked() ? theme::RAISED : theme::PANEL);
        painter.drawRoundedRect(rect(), 7, 7);
    }
    painter.setFont(theme::font(14, isChecked() ? QFont::DemiBold : QFont::Medium));
    painter.setPen(isChecked() ? theme::TEXT : theme::MUTED);
    painter.drawText(rect().adjusted(12, 0, -28, 0), Qt::AlignLeft | Qt::AlignVCenter, text());
    if (!key.isEmpty()) {
        painter.setFont(theme::font(12, QFont::Medium));
        painter.setPen(theme::MUTED);
        painter.drawText(rect().adjusted(0, 0, -30, 0), Qt::AlignRight | Qt::AlignVCenter, key);
    }
    if (active) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme::ACCENT);
        painter.drawEllipse(QPointF(width() - 16, height() / 2.0), 3.5, 3.5);
    }
    if (hasFocus()) drawFocus(painter, rect(), 7);
}

GameButton::GameButton(const QString& title, const QString& detail) : detail(detail) {
    setText(title);
    setAccessibleDescription(detail);
    setToolTip(detail);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(60);
    setFocusPolicy(Qt::TabFocus);
}

void GameButton::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(underMouse() || hasFocus() ? theme::ACCENT : theme::BORDER, 1));
    painter.setBrush(theme::PANEL);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
    QRect content = rect().adjusted(16, 9, -16, -9);
    painter.setFont(theme::font(14, QFont::DemiBold));
    painter.setPen(theme::TEXT);
    painter.drawText(content, Qt::AlignLeft | Qt::AlignTop, text());
    painter.setFont(theme::font(12));
    painter.setPen(theme::MUTED);
    painter.drawText(content, Qt::AlignLeft | Qt::AlignBottom, painter.fontMetrics().elidedText(detail, Qt::ElideMiddle, content.width()));
}
