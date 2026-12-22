#include "module/hud.hpp"

#include <algorithm>

namespace {
enum class Sort {
    Length,
    Alphabet,
};
}

Hud::Hud() : Module("HUD", "Shows live information on top of the game. Drag the items to place them.") {
    settings = {
        Setting::position("watermark-position", 0, 0),
        Setting::position("fps-position", 0, 0.1),
        Setting::position("coordinates-position", 0, 0.2),
        Setting::position("modules-position", 1, 0),
        Setting::toggle("watermark", "Watermark", false),
        Setting::toggle("version", "Watermark version", true),
        Setting::toggle("fps", "FPS", false),
        Setting::toggle("coordinates", "Coordinates", false),
        Setting::toggle("modules", "ArrayList", true),
        Setting::toggle("flip", "Flip in lower half", true),
        Setting::toggle("shadow", "Text shadow", true),
        Setting::toggle("background", "Background", false),
        Setting::toggle("streamproof", "Streamproof", true),
        Setting::number("scale", "Text size", 100, 50, 250, 10, "%"),
        Setting::choice("sort", "Sort ArrayList by", static_cast<int>(Sort::Length), {"Length", "Alphabet"}),
        Setting::color("text-color", "Info color", 0xffffff),
        Setting::color("modules-color", "ArrayList color", 0xff7a1a),
    };
    enabled = true;
}

std::vector<std::string> Hud::arrange(std::vector<std::string> modules) const {
    std::sort(modules.begin(), modules.end());
    if (choice<Sort>("sort") == Sort::Length) {
        std::stable_sort(modules.begin(), modules.end(), [](const std::string& left, const std::string& right) {
            return left.size() > right.size();
        });
    }
    // The first entry stays closest to the screen edge
    if (on("flip") && setting("modules-position").upper > 0.5) std::reverse(modules.begin(), modules.end());
    return modules;
}

HudFrame Hud::frame(const Content& content) const {
    HudFrame frame;
    frame.scale = number("scale") / 100;
    frame.shadow = on("shadow");
    frame.background = on("background");
    auto add = [&](const std::string& id, std::vector<std::string> lines, const std::string& color) {
        if (!on(id) || lines.empty() || lines.front().empty()) return;
        const Setting& position = setting(id + "-position");
        frame.elements.push_back({position.id, std::move(lines), position.value, position.upper, static_cast<std::uint32_t>(number(color))});
    };
    add("watermark", {on("version") ? "Oncilla v" ONCILLA_VERSION : "Oncilla"}, "text-color");
    add("fps", {content.fps}, "text-color");
    add("coordinates", {content.coordinates}, "text-color");
    add("modules", arrange(content.modules), "modules-color");
    return frame;
}
