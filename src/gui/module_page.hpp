#pragma once

#include "engine.hpp"
#include "gui/widgets.hpp"

#include <QWidget>

class ModulePage : public QWidget {
    Q_OBJECT

public:
    ModulePage(Engine& engine, std::size_t index);

    void sync(bool enabled);

signals:
    void changed();

private:
    QWidget* createControl(const Setting& setting);

    template <typename Action>
    void withModule(Action&& action) {
        engine.withModules([&](auto& modules) {
            action(*modules[index]);
        });
    }

    Engine& engine;
    const std::size_t index;
    Switch* toggle;
};
