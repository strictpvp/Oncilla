#include "gui/module_page.hpp"
#include "gui/hud_preview.hpp"
#include "gui/theme.hpp"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <algorithm>

namespace {
constexpr int COLUMNS = 2;
constexpr int PREVIEW_TOGGLES = 6;
}

ModulePage::ModulePage(Engine& engine, std::size_t index) : engine(engine), index(index) {
    QString name, description, keyName;
    bool enabled = false;
    std::vector<Setting> settings;
    withModule([&](const Module& module) {
        name = QString::fromStdString(module.name);
        description = QString::fromStdString(module.description);
        keyName = QString::fromStdString(module.keyName);
        enabled = module.enabled;
        settings = module.settings;
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 22, 28, 22);
    layout->setSpacing(4);

    auto* header = new QHBoxLayout;
    header->setSpacing(12);
    auto* title = new QLabel(name);
    title->setFont(theme::font(22, QFont::Bold));
    auto* key = new KeyButton(keyName);
    key->setAccessibleName(name + " toggle key");
    connect(key, &KeyButton::picked, this, [this](int code, const QString& pickedName) {
        withModule([&](Module& module) {
            module.key = code;
            module.keyName = pickedName.toStdString();
        });
        emit changed();
    });
    toggle = new Switch(name, {42, 24});
    toggle->sync(enabled);
    connect(toggle, &QAbstractButton::toggled, this, [this](bool checked) {
        withModule([&](Module& module) {
            module.enabled = checked;
        });
        emit changed();
    });
    header->addWidget(title, 1);
    header->addWidget(key);
    header->addWidget(toggle);
    layout->addLayout(header);
    layout->addWidget(theme::mutedLabel(description));
    layout->addSpacing(18);

    bool preview = std::any_of(settings.begin(), settings.end(), [](const Setting& setting) {
        return setting.kind == Setting::Kind::Position;
    });
    auto* toggles = new QVBoxLayout;
    toggles->setSpacing(10);
    if (preview) {
        auto* row = new QHBoxLayout;
        row->setSpacing(28);
        auto* screen = new HudPreview(engine);
        connect(screen, &HudPreview::moved, this, &ModulePage::changed);
        connect(this, &ModulePage::changed, screen, qOverload<>(&QWidget::update));
        row->addWidget(screen);
        row->addLayout(toggles, 1);
        layout->addLayout(row);
        layout->addSpacing(14);
    }

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(32);
    grid->setVerticalSpacing(18);
    int cell = 0;
    for (const Setting& setting : settings) {
        if (setting.kind == Setting::Kind::Position) continue;
        QWidget* control = createControl(setting);
        if (preview && setting.kind == Setting::Kind::Toggle && toggles->count() < PREVIEW_TOGGLES) {
            toggles->addWidget(control);
            continue;
        }
        grid->addWidget(control, cell / COLUMNS, cell % COLUMNS);
        cell++;
    }
    toggles->addStretch();
    for (int column = 0; column < COLUMNS; column++) {
        grid->setColumnStretch(column, 1);
        grid->setColumnMinimumWidth(column, 200);
    }
    layout->addLayout(grid);
    layout->addStretch();
}

QWidget* ModulePage::createControl(const Setting& setting) {
    auto change = [this, id = setting.id](double value, double upper) {
        withModule([&](Module& module) {
            module.setting(id).assign(value, upper);
        });
        emit changed();
    };
    QString name = QString::fromStdString(setting.label);

    if (setting.kind == Setting::Kind::Toggle) {
        auto* row = new QWidget;
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 2, 0, 2);
        auto* box = new Switch(name, {32, 18});
        box->sync(setting.value > 0);
        connect(box, &QAbstractButton::toggled, this, [change](bool checked) {
            change(checked, 0);
        });
        layout->addWidget(theme::mutedLabel(name), 1);
        layout->addWidget(box);
        return row;
    }
    if (setting.kind == Setting::Kind::Color) {
        auto* button = new ColorButton(name, QColor::fromRgb(static_cast<QRgb>(setting.value)));
        connect(button, &ColorButton::picked, this, [change](const QColor& color) {
            change(color.rgb() & 0xffffff, 0);
        });
        return button;
    }
    if (setting.kind == Setting::Kind::Choice) {
        QStringList options;
        for (const std::string& option : setting.options) {
            options << QString::fromStdString(option);
        }
        auto* group = new QWidget;
        auto* layout = new QVBoxLayout(group);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(8);
        auto* segments = new Segments(options, static_cast<int>(setting.value));
        segments->setAccessibleName(name);
        connect(segments, &Segments::changed, this, [change](int option) {
            change(option, 0);
        });
        layout->addWidget(theme::mutedLabel(name));
        layout->addWidget(segments);
        return group;
    }

    auto position = [&](double value) {
        return qRound((value - setting.minimum) / setting.step);
    };
    bool range = setting.kind == Setting::Kind::Range;
    auto* slider = new ValueSlider(name, position(setting.maximum), position(setting.value), range ? position(setting.upper) : 0, range);
    slider->setFormat(setting.minimum, setting.step, QString::fromStdString(setting.unit));
    connect(slider, &ValueSlider::changed, this, [change, minimum = setting.minimum, step = setting.step](int lower, int upper) {
        change(minimum + lower * step, minimum + upper * step);
    });
    return slider;
}

void ModulePage::sync(bool enabled) {
    toggle->sync(enabled);
}
