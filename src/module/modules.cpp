#include "module/modules.hpp"
#include "module/aim_assist.hpp"
#include "module/anti_bot.hpp"
#include "module/auto_tool.hpp"
#include "module/clicker.hpp"
#include "module/esp.hpp"
#include "module/hud.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

using namespace std::chrono_literals;

Setting Setting::toggle(std::string id, std::string label, bool on) {
    return {Kind::Toggle, std::move(id), std::move(label), on ? 1.0 : 0.0, 0, 0, 1, 1, {}, {}};
}

Setting Setting::number(std::string id, std::string label, double value, double minimum, double maximum, double step, std::string unit) {
    return {Kind::Number, std::move(id), std::move(label), value, 0, minimum, maximum, step, std::move(unit), {}};
}

Setting Setting::range(std::string id, std::string label, double lower, double upper, double minimum, double maximum, double step, std::string unit) {
    return {Kind::Range, std::move(id), std::move(label), lower, upper, minimum, maximum, step, std::move(unit), {}};
}

Setting Setting::choice(std::string id, std::string label, int index, std::vector<std::string> options) {
    double last = static_cast<double>(options.size()) - 1;
    return {Kind::Choice, std::move(id), std::move(label), static_cast<double>(index), 0, 0, last, 1, {}, std::move(options)};
}

Setting Setting::color(std::string id, std::string label, int rgb) {
    return {Kind::Color, std::move(id), std::move(label), static_cast<double>(rgb), 0, 0, 0xffffff, 1, {}, {}};
}

Setting Setting::position(std::string id, double x, double y) {
    return {Kind::Position, std::move(id), {}, x, y, 0, 1, 0.001, {}, {}};
}

void Setting::assign(double nextValue, double nextUpper) {
    auto snap = [&](double number) {
        return std::clamp(minimum + std::round((number - minimum) / step) * step, minimum, maximum);
    };
    if (!std::isfinite(nextValue) || !std::isfinite(nextUpper)) return;
    value = snap(nextValue);
    if (paired()) upper = snap(nextUpper);
    if (kind == Kind::Range) upper = std::max(value, upper);
}

const Setting& Module::setting(const std::string& id) const {
    for (const Setting& setting : settings) {
        if (setting.id == id) return setting;
    }
    throw std::out_of_range(name + "." + id);
}

Setting& Module::setting(const std::string& id) {
    return const_cast<Setting&>(std::as_const(*this).setting(id));
}

namespace {
class MouseDelayFix : public Module {
public:
    MouseDelayFix() : Module("MouseDelayFix", "Hits land exactly where you look, without the one-tick lag of 1.8.9.") {
        only189 = true;
    }

    void tick(Context& context) override {
        // 1.8.9 picks targets with the head rotation, which only follows the view once per tick
        if (context.now - lastUpdate < 8ms) return;
        if (context.writes.empty() && !context.game.headLags()) return;
        lastUpdate = context.now;
        context.writes.push_back([&game = context.game] {
            game.syncHead();
        });
    }

private:
    std::chrono::steady_clock::time_point lastUpdate{};
};

class NoClickDelay : public Module {
public:
    NoClickDelay() : Module("NoClickDelay", "Removes the attack lockout after a missed swing.") {
        only189 = true;
    }

    void tick(Context& context) override {
        if (context.game.clickDelay() <= 0 || !context.mouse.left) return;
        context.writes.push_back([&game = context.game] {
            game.clearClickDelay();
        });
    }
};
}

std::vector<std::unique_ptr<Module>> createModules() {
    std::vector<std::unique_ptr<Module>> modules;
    modules.push_back(std::make_unique<AimAssist>());
    modules.push_back(std::make_unique<LeftClicker>());
    modules.push_back(std::make_unique<RightClicker>());
    modules.push_back(std::make_unique<MouseDelayFix>());
    modules.push_back(std::make_unique<NoClickDelay>());
    modules.push_back(std::make_unique<AutoTool>());
    modules.push_back(std::make_unique<AntiBot>());
    modules.push_back(std::make_unique<Esp>());
    modules.push_back(std::make_unique<Hud>());
    return modules;
}
