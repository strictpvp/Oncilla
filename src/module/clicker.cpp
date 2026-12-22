#include "module/clicker.hpp"

#include <algorithm>

using namespace std::chrono_literals;

namespace {
enum class Items {
    Any,
    SkipConsumables,
    BlocksOnly,
};
}

Clicker::Clicker(std::string name, std::string description, MouseButton button) : Module(std::move(name), std::move(description)), button(button) {
    settings = {
        Setting::range("cps", "Click speed", 9, 13, 1, 20, 1, "CPS"),
        Setting::toggle("hold", "Only while holding the button", true),
    };
}

std::string Clicker::info() const {
    const Setting& cps = setting("cps");
    std::string lower = std::to_string(static_cast<int>(cps.value));
    std::string upper = std::to_string(static_cast<int>(cps.upper));
    return lower == upper ? lower : lower + "-" + upper;
}

// The speed drifts slowly, single clicks scatter around it, and now and then the finger hesitates
double Clicker::nextGap() {
    if (untilPause-- <= 0) {
        // Longer than four game ticks, so the server sees the pause as well
        untilPause = std::uniform_int_distribution(7, 20)(random);
        return std::uniform_real_distribution(0.21, 0.3)(random);
    }
    const Setting& cps = setting("cps");
    pace = std::clamp(pace + std::normal_distribution(0.0, 0.15)(random), 0.0, 1.0);
    double speed = cps.value + (cps.upper - cps.value) * pace;
    return std::max(std::lognormal_distribution(0.0, 0.16)(random) / speed, 0.03);
}

void Clicker::send(Context& context, bool next) {
    down = next;
    context.window.sendButton(context.game.memory().pid(), button, down);
}

void Clicker::press(Context& context, Clock::time_point planned) {
    if (!down) send(context, true);
    double gap = nextGap();
    double hold = std::min(gap * std::uniform_real_distribution(0.35, 0.6)(random), 0.09);
    auto after = [&](double seconds) {
        return planned + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
    };
    releaseAt = after(hold);
    pressAt = after(gap);
}

void Clicker::tick(Context& context) {
    bool held = context.mouse[button];
    if ((on("hold") && !held) || !allowed(context.game)) {
        // Give the button back in the state the player really has it in
        if (clicking && down != held) send(context, held);
        clicking = false;
        return;
    }
    if (!clicking) {
        clicking = true;
        down = held;
        press(context, context.now);
    } else if (down && context.now >= releaseAt) {
        send(context, false);
    } else if (!down && context.now >= pressAt) {
        press(context, context.now - pressAt > 20ms ? context.now : pressAt);
    }
}

void Clicker::reset(Context& context) {
    if (clicking && down && !context.mouse[button]) send(context, false);
    clicking = false;
}

LeftClicker::LeftClicker() : Clicker("LeftClicker", "Attacks repeatedly at a varying speed.", MouseButton::Left) {
    settings.push_back(Setting::toggle("mining", "Pause while aiming at blocks", true));
}

bool LeftClicker::allowed(const Game& game) const {
    return !on("mining") || (!game.lookingAtBlock() && !game.breakingBlock());
}

RightClicker::RightClicker() : Clicker("RightClicker", "Uses the held item repeatedly at a varying speed.", MouseButton::Right) {
    settings.push_back(Setting::choice("items", "Works with", static_cast<int>(Items::SkipConsumables), {"Any item", "No consumables", "Blocks"}));
}

bool RightClicker::allowed(const Game& game) const {
    HeldItem item = game.heldItem();
    switch (choice<Items>("items")) {
        case Items::BlocksOnly:
            return item == HeldItem::Block;
        case Items::SkipConsumables:
            return item == HeldItem::None || item == HeldItem::Block || item == HeldItem::Other;
        default:
            return true;
    }
}
