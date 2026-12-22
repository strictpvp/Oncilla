#pragma once

#include <QWidget>

class StreamProof {
public:
    static const char* const REQUIREMENT;

    ~StreamProof();

    // Returns false if windows cannot be hidden from screen capture here
    bool set(bool enabled);
    // Must be called for every overlay window before it is shown
    bool cover(QWidget& window);

private:
    bool apply(bool enabled);

    bool requested = false;
    bool working = true;
    [[maybe_unused]] WId covered = 0;
};
