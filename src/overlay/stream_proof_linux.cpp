#include "overlay/stream_proof.hpp"

#include <QCoreApplication>
#include <QDBusInterface>
#include <QDBusReply>
#include <QRegularExpression>
#include <QTemporaryFile>

#include <utility>

namespace {
constexpr const char* SERVICE = "org.kde.KWin";
constexpr const char* PLUGIN = "oncilla-streamproof";

// Only the compositor can hide a window, and KWin exposes that to its scripts
constexpr const char* SCRIPT = R"(
const apply = (window) => {
    if (window.pid === %1) window.excludeFromCapture = %2;
};
workspace.windowList().forEach(apply);
if (%2) workspace.windowAdded.connect(apply);
)";
}

const char* const StreamProof::REQUIREMENT = "KWin 6.8 or newer";

StreamProof::~StreamProof() {
    if (requested) apply(false);
}

bool StreamProof::set(bool enabled) {
    if (enabled != requested) {
        requested = enabled;
        working = apply(enabled) || !enabled;
    }
    return working;
}

bool StreamProof::cover(QWidget&) {
    // The script covers new windows by itself
    return true;
}

bool StreamProof::apply(bool enabled) {
    QDBusInterface scripting(SERVICE, "/Scripting", "org.kde.kwin.Scripting");
    QDBusReply<QString> support = QDBusInterface(SERVICE, "/KWin", "org.kde.KWin").call("supportInformation");
    static const QRegularExpression pattern("KWin version: (\\d+)\\.(\\d+)");
    auto version = pattern.match(support.value());
    bool capable = std::pair(version.captured(1).toInt(), version.captured(2).toInt()) >= std::pair(6, 8);
    if (!scripting.isValid() || !capable) return false;

    QTemporaryFile file;
    if (!file.open()) return false;
    file.write(QString(SCRIPT).arg(QCoreApplication::applicationPid()).arg(enabled ? "true" : "false").toUtf8());
    file.close();
    scripting.call("unloadScript", PLUGIN);
    QDBusReply<int> id = scripting.call("loadScript", file.fileName(), PLUGIN);
    if (!id.isValid() || id.value() < 0) return false;
    QDBusReply<void> run = QDBusInterface(SERVICE, QString("/Scripting/Script%1").arg(id.value()), "org.kde.kwin.Script").call("run");
    if (!enabled) scripting.call("unloadScript", PLUGIN);
    return run.isValid();
}
