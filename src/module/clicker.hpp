#pragma once

#include "module/modules.hpp"

#include <random>

class Clicker : public Module {
public:
    void tick(Context& context) override;
    void reset(Context& context) override;
    std::string info() const override;

protected:
    Clicker(std::string name, std::string description, MouseButton button);

    virtual bool allowed(const Game& game) const = 0;

private:
    using Clock = std::chrono::steady_clock;

    double nextGap();
    void press(Context& context, Clock::time_point planned);
    void send(Context& context, bool next);

    const MouseButton button;
    std::mt19937 random{std::random_device{}()};
    bool clicking = false;
    bool down = false;
    Clock::time_point releaseAt{};
    Clock::time_point pressAt{};
    // Current speed within the configured range, from 0 to 1
    double pace = 0.5;
    int untilPause = 0;
};

class LeftClicker : public Clicker {
public:
    LeftClicker();

protected:
    bool allowed(const Game& game) const override;
};

class RightClicker : public Clicker {
public:
    RightClicker();

protected:
    bool allowed(const Game& game) const override;
};
