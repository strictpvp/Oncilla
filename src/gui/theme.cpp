#include "gui/theme.hpp"

#include <QPalette>

namespace theme {
void apply(QApplication& application) {
    QApplication::setStyle("Fusion");
    QPalette palette;
    palette.setColor(QPalette::Window, BACKGROUND);
    palette.setColor(QPalette::WindowText, TEXT);
    palette.setColor(QPalette::Base, PANEL);
    palette.setColor(QPalette::Text, TEXT);
    palette.setColor(QPalette::Button, RAISED);
    palette.setColor(QPalette::ButtonText, TEXT);
    palette.setColor(QPalette::ToolTipBase, RAISED);
    palette.setColor(QPalette::ToolTipText, TEXT);
    palette.setColor(QPalette::Highlight, ACCENT);
    palette.setColor(QPalette::HighlightedText, BACKGROUND);
    application.setPalette(palette);
    application.setFont(font(13));
}

QFont font(int pixels, QFont::Weight weight) {
    QFont font;
    font.setFamilies({"Inter", "Segoe UI", "Noto Sans", "Noto Sans CJK KR", "DejaVu Sans"});
    font.setPixelSize(pixels);
    font.setWeight(weight);
    return font;
}

QLabel* mutedLabel(const QString& text) {
    auto* label = new QLabel(text);
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, MUTED);
    label->setPalette(palette);
    label->setFont(font(13));
    return label;
}

QColor blend(const QColor& from, const QColor& to, double amount) {
    auto mix = [amount](int a, int b) {
        return qRound(a + (b - a) * amount);
    };
    return {mix(from.red(), to.red()), mix(from.green(), to.green()), mix(from.blue(), to.blue())};
}
}
