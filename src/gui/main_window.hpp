#pragma once

#include "engine.hpp"
#include "gui/module_page.hpp"

#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <vector>

class MainWindow : public QWidget {
    Q_OBJECT

public:
    MainWindow(Engine& engine, const QString& overlayProblem);

    void showOverlayProblem(const QString& problem);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    struct ModuleView {
        MenuItem* item;
        ModulePage* page;
        bool only189;
    };

    QWidget* createAccessPage();
    QWidget* createChoicePage();
    QWidget* createModulesPage();
    void showState(const Engine::State& state);
    void showChoices(const QList<Engine::GameInfo>& games);
    void refresh();
    void grantPermission();

    Engine& engine;
    QWidget* accessPage;
    QWidget* choicePage;
    QWidget* modulesPage;
    QPushButton* grant;
    QVBoxLayout* choices;
    QStackedWidget* stack;
    QLabel* overlayStatus;
    QLabel* indicator;
    QLabel* statusTitle;
    QLabel* statusDetail;
    QPushButton* switchGame;
    std::vector<ModuleView> views;
};
