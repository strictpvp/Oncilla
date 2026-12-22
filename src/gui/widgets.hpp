#pragma once

#include <QAbstractButton>
#include <QPushButton>
#include <QVariantAnimation>
#include <QWidget>

#include <vector>

class Switch : public QAbstractButton {
    Q_OBJECT

public:
    Switch(const QString& accessibleName, QSize size);

    void sync(bool checked);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QVariantAnimation animation;
};

class ValueSlider : public QWidget {
    Q_OBJECT

public:
    ValueSlider(const QString& label, int steps, int lower, int upper, bool range);

    void setFormat(double minimum, double step, const QString& unit);

signals:
    void changed(int lower, int upper);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    QRectF track() const;
    double handle(int position) const;
    int positionAt(double x) const;
    void move(int position);
    QString text() const;

    const QString label;
    const int steps;
    const bool range;
    int lower;
    int upper;
    bool movingUpper = false;
    double minimum = 0;
    double step = 1;
    QString unit;
};

class Segments : public QWidget {
    Q_OBJECT

public:
    Segments(const QStringList& options, int current);

signals:
    void changed(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void select(int index);

    std::vector<QRectF> areas() const;

    const QStringList options;
    int current;
};

class KeyButton : public QPushButton {
    Q_OBJECT

public:
    explicit KeyButton(const QString& name);

signals:
    void picked(int key, const QString& name);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    void finish();

    QString name;
    bool capturing = false;
};

class ColorButton : public QAbstractButton {
    Q_OBJECT

public:
    ColorButton(const QString& label, const QColor& color);

signals:
    void picked(const QColor& color);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QColor color;
};

class MenuItem : public QAbstractButton {
    Q_OBJECT

public:
    explicit MenuItem(const QString& name);

    void setActive(bool active);
    void setKey(const QString& name);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    bool active = false;
    QString key;
};

class GameButton : public QAbstractButton {
    Q_OBJECT

public:
    GameButton(const QString& title, const QString& detail);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    const QString detail;
};
