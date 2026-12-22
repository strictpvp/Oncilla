#include "core/lifecycle.hpp"
#include "engine.hpp"
#include "gui/main_window.hpp"
#include "gui/theme.hpp"
#include "overlay/overlay.hpp"

#include <QApplication>
#include <QCommandLineParser>

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QApplication::setApplicationName("oncilla");
    QApplication::setApplicationVersion(ONCILLA_VERSION);
    QApplication::setDesktopFileName("oncilla");
    theme::apply(application);
    QApplication::setQuitOnLastWindowClosed(false);

    QCommandLineParser arguments;
    arguments.addHelpOption();
    arguments.addVersionOption();
    QCommandLineOption pid("pid", "Only attach to the game with this PID.", "pid", "0");
    arguments.addOption(pid);
    arguments.process(application);

    lifecycle::prepareTimers();
    Engine engine(arguments.value(pid).toInt());
    Overlay overlay(engine);
    MainWindow window(engine, overlay.unavailableReason());
    QObject::connect(&overlay, &Overlay::problemChanged, &window, &MainWindow::showOverlayProblem);

    lifecycle::closeOnSignal(window);

    window.show();
    engine.start();
    return QApplication::exec();
}
