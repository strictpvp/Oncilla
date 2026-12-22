#include "gui/main_window.hpp"
#include "gui/permission.hpp"
#include "core/process.hpp"
#include "gui/theme.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QVBoxLayout>

#include <algorithm>

namespace {
constexpr QSize MAIN_SIZE(880, 560);
constexpr int MENU_WIDTH = 208;
constexpr int DIALOG_WIDTH = 440;

QPushButton* createButton(const QString& text) {
    auto* button = new QPushButton(text);
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::TabFocus);
    button->setFont(theme::font(14, QFont::DemiBold));
    button->setStyleSheet(QString("QPushButton { background: %1; color: %2; border: none; border-radius: 7px; padding: 10px 18px; }"
                                  "QPushButton:hover, QPushButton:focus { background: %3; }"
                                  "QPushButton:disabled { background: %4; }")
                              .arg(theme::ACCENT.name(), theme::BACKGROUND.name(), theme::ACCENT.lighter(115).name(), theme::INACTIVE.name()));
    return button;
}

QVBoxLayout* createDialog(QWidget* page, const QString& title, const QString& text) {
    page->setFixedWidth(DIALOG_WIDTH);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 26, 28, 28);
    layout->setSpacing(8);
    auto* heading = new QLabel(title);
    heading->setFont(theme::font(20, QFont::Bold));
    auto* explanation = theme::mutedLabel(text);
    explanation->setWordWrap(true);
    explanation->setFixedHeight(explanation->heightForWidth(DIALOG_WIDTH - 56));
    layout->addWidget(heading);
    layout->addWidget(explanation);
    layout->addSpacing(12);
    return layout;
}
}

MainWindow::MainWindow(Engine& engine, const QString& overlayProblem) : engine(engine) {
    setWindowTitle("Oncilla");
    // Holds the initial focus and takes it back on a click next to a control
    setFocusPolicy(Qt::ClickFocus);
    setFocus();
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    accessPage = createAccessPage();
    choicePage = createChoicePage();
    modulesPage = createModulesPage();
    showOverlayProblem(overlayProblem);
    for (QWidget* page : {accessPage, choicePage, modulesPage}) {
        page->hide();
        layout->addWidget(page);
    }

    connect(&engine, &Engine::stateChanged, this, &MainWindow::showState);
    connect(&engine, &Engine::modulesChanged, this, &MainWindow::refresh);
    Engine::State initial;
    if (!Process::accessAllowed()) initial.status = Engine::Status::NoPermission;
    showState(initial);
    refresh();
}

QWidget* MainWindow::createAccessPage() {
    auto* page = new QWidget;
    auto* layout = createDialog(page, "Allow access to Minecraft", permission::EXPLANATION);
    grant = createButton(permission::ACTION);
    connect(grant, &QPushButton::clicked, this, &MainWindow::grantPermission);
    layout->addWidget(grant);
    return page;
}

QWidget* MainWindow::createChoicePage() {
    auto* page = new QWidget;
    auto* layout = createDialog(page, "Choose a game", "More than one Minecraft is running.");
    choices = new QVBoxLayout;
    choices->setSpacing(8);
    layout->addLayout(choices);
    return page;
}

QWidget* MainWindow::createModulesPage() {
    auto* page = new QWidget;
    page->setFixedSize(MAIN_SIZE);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* menu = new QWidget;
    menu->setFixedWidth(MENU_WIDTH);
    menu->setAutoFillBackground(true);
    QPalette palette = menu->palette();
    palette.setColor(QPalette::Window, theme::PANEL);
    menu->setPalette(palette);
    auto* entries = new QVBoxLayout(menu);
    entries->setContentsMargins(12, 14, 12, 16);
    entries->setSpacing(3);

    struct Entry {
        QString name;
        bool only189;
    };
    auto modules = engine.withModules([](auto& modules) {
        std::vector<Entry> entries;
        for (const auto& module : modules) {
            entries.push_back({QString::fromStdString(module->name), module->only189});
        }
        return entries;
    });
    stack = new QStackedWidget;
    for (std::size_t i = 0; i < modules.size(); i++) {
        auto* item = new MenuItem(modules[i].name);
        auto* content = new ModulePage(engine, i);
        connect(item, &QAbstractButton::toggled, this, [this, content](bool selected) {
            if (selected) stack->setCurrentWidget(content);
        });
        connect(content, &ModulePage::changed, this, &MainWindow::refresh);
        entries->addWidget(item);
        stack->addWidget(content);
        views.push_back({item, content, modules[i].only189});
    }
    views.front().item->setChecked(true);
    entries->addStretch();

    overlayStatus = theme::mutedLabel("Overlay unavailable");
    overlayStatus->setContentsMargins(8, 0, 0, 6);
    entries->addWidget(overlayStatus);
    auto* row = new QHBoxLayout;
    row->setContentsMargins(8, 0, 0, 0);
    row->setSpacing(8);
    indicator = new QLabel;
    indicator->setFixedSize(8, 8);
    statusTitle = new QLabel;
    statusTitle->setFont(theme::font(13, QFont::DemiBold));
    row->addWidget(indicator);
    row->addWidget(statusTitle, 1);
    entries->addLayout(row);
    statusDetail = theme::mutedLabel({});
    statusDetail->setFont(theme::font(12));
    statusDetail->setWordWrap(true);
    statusDetail->setContentsMargins(8, 0, 0, 0);
    entries->addWidget(statusDetail);
    switchGame = new QPushButton("Switch game");
    switchGame->setCursor(Qt::PointingHandCursor);
    switchGame->setFocusPolicy(Qt::TabFocus);
    switchGame->setStyleSheet(QString("QPushButton { background: %1; border: none; border-radius: 6px; padding: 7px; }"
                                      "QPushButton:hover, QPushButton:focus { background: %2; }")
                                  .arg(theme::RAISED.name(), theme::HOVER.name()));
    connect(switchGame, &QPushButton::clicked, this, [this] {
        this->engine.switchGame();
    });
    entries->addSpacing(6);
    entries->addWidget(switchGame);

    layout->addWidget(menu);
    layout->addWidget(stack, 1);
    return page;
}

void MainWindow::showOverlayProblem(const QString& problem) {
    overlayStatus->setToolTip(problem);
    overlayStatus->setVisible(!problem.isEmpty());
}

void MainWindow::showState(const Engine::State& state) {
    using Status = Engine::Status;
    bool choosing = state.status == Status::Choosing;
    bool blocked = state.status == Status::NoPermission;
    if (choosing) showChoices(state.games);
    for (QWidget* page : {accessPage, choicePage, modulesPage}) {
        page->hide();
    }
    (blocked ? accessPage : choosing ? choicePage : modulesPage)->show();
    if (blocked || choosing) return;

    QString title = "Looking for Minecraft";
    QString detail = "Start 1.7.10 or 1.8.9";
    QColor color = theme::INACTIVE;
    if (state.status == Status::Attached) {
        title = state.games.front().version;
        detail = QString("Connected, PID %1").arg(state.games.front().pid);
        color = theme::GOOD;
    } else if (state.status == Status::Waiting) {
        title = "Game not ready";
        detail = "Still loading, or an unknown client";
    } else if (state.status == Status::Unsupported) {
        title = "Game not supported";
        detail = "Needs 1.7.10 or 1.8.9 without ZGC or Shenandoah";
        color = theme::BAD;
    }
    statusTitle->setText(title);
    statusDetail->setText(detail);
    indicator->setStyleSheet(QString("background: %1; border-radius: 4px;").arg(color.name()));
    switchGame->setVisible(state.canSwitch);

    for (ModuleView& view : views) {
        bool available = !view.only189 || state.supports189;
        if (!available && view.item->isChecked()) views.front().item->setChecked(true);
        view.item->setVisible(available);
    }
}

void MainWindow::showChoices(const QList<Engine::GameInfo>& games) {
    while (QLayoutItem* old = choices->takeAt(0)) {
        old->widget()->hide();
        old->widget()->deleteLater();
        delete old;
    }
    for (const Engine::GameInfo& game : games) {
        auto* button = new GameButton(QString("%1, PID %2").arg(game.version).arg(game.pid), game.directory);
        connect(button, &QAbstractButton::clicked, this, [this, pid = game.pid] {
            engine.selectGame(pid);
        });
        choices->addWidget(button);
    }
}

void MainWindow::refresh() {
    engine.withModules([this](auto& modules) {
        for (std::size_t i = 0; i < views.size(); i++) {
            views[i].item->setActive(modules[i]->enabled);
            views[i].item->setKey(QString::fromStdString(modules[i]->keyName));
            views[i].page->sync(modules[i]->enabled);
        }
    });
}

void MainWindow::grantPermission() {
    grant->setEnabled(false);
    permission::request(this, [this](bool granted, const QString& error) {
        grant->setEnabled(true);
        if (!error.isEmpty()) QMessageBox::warning(this, "Oncilla", error);
        if (granted && close()) permission::restart();
    });
}

void MainWindow::closeEvent(QCloseEvent* event) {
    engine.stop();
    event->accept();
    QApplication::quit();
}
