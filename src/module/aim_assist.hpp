#pragma once

#include "module/modules.hpp"

#include <optional>

class AimAssist : public Module {
public:
    AimAssist();

    void tick(Context& context) override;
    void reset(Context& context) override;
    std::string info() const override;

private:
    struct Axis {
        // Returns whole mouse steps and keeps the rest for the next call
        int advance(double error, double stiffness, double seconds, double step);

        double velocity = 0;
        double pending = 0;
    };

    struct Offset {
        double yaw;
        double pitch;
    };

    std::optional<Offset> select(const std::vector<Target>& targets, const View& view, std::chrono::steady_clock::time_point now);

    std::optional<int> targetId;
    std::string targetName;
    std::chrono::steady_clock::time_point lastSeen{};
    std::chrono::steady_clock::time_point lastUpdate{};
    Axis yaw;
    Axis pitch;
};
