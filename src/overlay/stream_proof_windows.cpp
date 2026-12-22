#include "overlay/stream_proof.hpp"

#include <QOperatingSystemVersion>

#include <windows.h>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

const char* const StreamProof::REQUIREMENT = "Windows 10 version 2004 or newer";

StreamProof::~StreamProof() = default;

bool StreamProof::set(bool enabled) {
    if (enabled != requested) {
        requested = enabled;
        covered = 0;
        working = apply(enabled);
    }
    return working;
}

bool StreamProof::apply(bool enabled) {
    // Older versions show a black rectangle instead of leaving the window out
    return !enabled || QOperatingSystemVersion::current() >= QOperatingSystemVersion(QOperatingSystemVersion::Windows, 10, 0, 19041);
}

bool StreamProof::cover(QWidget& window) {
    WId id = window.winId();
    if (id == covered || !working) return working;
    bool done = SetWindowDisplayAffinity(reinterpret_cast<HWND>(id), requested ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
    // Stays false until the option is changed, so the overlay is not created over and over
    working = done || !requested;
    covered = id;
    return working;
}
