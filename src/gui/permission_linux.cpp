#include "gui/permission.hpp"

#include <QCoreApplication>
#include <QProcess>
#include <QStandardPaths>

const char* const permission::EXPLANATION = "Your system blocks programs from reading each other's memory. Oncilla needs this permission to work. You will be asked for your password, then Oncilla restarts.";
const char* const permission::ACTION = "Grant access";

void permission::request(QWidget* parent, std::function<void(bool, const QString&)> done) {
    QString setcap = QStandardPaths::findExecutable("setcap");
    if (setcap.isEmpty()) setcap = QStandardPaths::findExecutable("setcap", {"/usr/sbin", "/sbin"});
    QString pkexec = QStandardPaths::findExecutable("pkexec");
    if (setcap.isEmpty() || pkexec.isEmpty()) {
        done(false, "This needs pkexec and setcap. Install polkit and libcap.");
        return;
    }
    auto* process = new QProcess(parent);
    QObject::connect(process, &QProcess::finished, parent, [process, done](int code) {
        process->deleteLater();
        // 126 means the user dismissed the authentication dialog
        bool failed = code != 0 && code != 126;
        done(code == 0, failed ? "Could not grant access.\n" + QString::fromLocal8Bit(process->readAllStandardError()) : QString());
    });
    process->start(pkexec, {setcap, "cap_sys_ptrace+ep", QCoreApplication::applicationFilePath()});
}

void permission::restart() {
    // File capabilities only apply to newly started processes
    QProcess::startDetached(QCoreApplication::applicationFilePath(), QCoreApplication::arguments().mid(1));
}
