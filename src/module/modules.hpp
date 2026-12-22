#pragma once

#include "game/game.hpp"
#include "overlay/window_tracker.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct Setting {
    enum class Kind {
        Toggle,
        Number,
        Range,
        Choice,
        Color,
        Position,
    };

    static Setting toggle(std::string id, std::string label, bool on);
    static Setting number(std::string id, std::string label, double value, double minimum, double maximum, double step, std::string unit = {});
    static Setting range(std::string id, std::string label, double lower, double upper, double minimum, double maximum, double step, std::string unit = {});
    static Setting choice(std::string id, std::string label, int index, std::vector<std::string> options);
    static Setting color(std::string id, std::string label, int rgb);
    static Setting position(std::string id, double x, double y);

    void assign(double value, double upper);

    bool paired() const {
        return kind == Kind::Range || kind == Kind::Position;
    }

    Kind kind;
    std::string id;
    std::string label;
    // Toggle: 0 or 1, Choice: option index, Color: RGB, Range: lower end, Position: x
    double value;
    // Range: upper end, Position: y
    double upper;
    double minimum;
    double maximum;
    double step;
    std::string unit;
    std::vector<std::string> options;
};

struct EspFrame {
    struct Box {
        double left, top, right, bottom;
        std::string label;
        // Negative while hidden
        double health;

        bool operator==(const Box&) const = default;
    };

    std::vector<Box> boxes;
    std::uint32_t color = 0;
    double width = 1;
    bool corners = false;

    bool operator==(const EspFrame&) const = default;
};

struct Context {
    Game& game;
    const WindowTracker& window;
    // Physically pressed buttons, not affected by the clickers
    MouseButtons mouse;
    bool playing;
    std::chrono::steady_clock::time_point now;
    std::vector<std::function<void()>> writes;
    BotFilter bots;
    EspFrame esp;
};

class Module {
public:
    Module(std::string name, std::string description) : name(std::move(name)), description(std::move(description)) {
    }

    virtual ~Module() = default;

    virtual void tick(Context&) {
    }

    // Called instead of tick, also while the module is off
    virtual void reset(Context&) {
    }

    virtual std::string info() const {
        return {};
    }

    const Setting& setting(const std::string& id) const;
    Setting& setting(const std::string& id);

    double number(const std::string& id) const {
        return setting(id).value;
    }

    bool on(const std::string& id) const {
        return setting(id).value > 0;
    }

    template <typename Option>
    Option choice(const std::string& id) const {
        return static_cast<Option>(static_cast<int>(setting(id).value));
    }

    const std::string name;
    const std::string description;
    std::vector<Setting> settings;
    bool only189 = false;
    // Keeps running while a screen such as the chat is open
    bool runsInScreens = false;
    bool enabled = false;
    int key = 0;
    std::string keyName;
};

std::vector<std::unique_ptr<Module>> createModules();
