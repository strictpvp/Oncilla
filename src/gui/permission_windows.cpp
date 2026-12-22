#include "gui/permission.hpp"

#include <QCoreApplication>
#include <QDir>

#include <windows.h>
#include <shellapi.h>

const char* const permission::EXPLANATION = "Minecraft runs as administrator, so Oncilla has to run as administrator too. Windows will ask you to confirm, then Oncilla restarts.";
const char* const permission::ACTION = "Restart as administrator";

void permission::request(QWidget* parent, std::function<void(bool, const QString&)> done) {
    std::wstring program = QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
    std::wstring arguments = QCoreApplication::arguments().mid(1).join(' ').toStdWString();
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.hwnd = reinterpret_cast<HWND>(parent->winId());
    info.lpVerb = L"runas";
    info.lpFile = program.c_str();
    info.lpParameters = arguments.c_str();
    info.nShow = SW_SHOWNORMAL;
    bool started = ShellExecuteExW(&info);
    done(started, started || GetLastError() == ERROR_CANCELLED ? QString() : QString("Could not restart as administrator."));
}

void permission::restart() {
    // The new process is already running and waits for this one to close
}
