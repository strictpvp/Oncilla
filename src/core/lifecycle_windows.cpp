#include "core/lifecycle.hpp"

#include <windows.h>
#include <timeapi.h>

void lifecycle::prepareTimers() {
    timeBeginPeriod(1);
    // Windows 11 otherwise ignores the timer period while the game covers the window
    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
}

void lifecycle::closeOnSignal(QWidget&) {
    // Qt already closes the windows when the user signs out or shuts down
}
