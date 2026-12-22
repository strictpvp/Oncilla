#pragma once

#include "module/modules.hpp"

#include <cstdint>

struct HudElement {
    std::string id;
    std::vector<std::string> lines;
    // 0 touches the left or top edge, 1 the right or bottom edge
    double x;
    double y;
    std::uint32_t color;
    // Sorting by length needs the font, so the painter does it
    bool byLength = false;
    bool reversed = false;

    bool operator==(const HudElement&) const = default;
};

struct HudFrame {
    std::vector<HudElement> elements;
    double scale = 1;
    bool shadow = true;
    bool background = false;

    bool operator==(const HudFrame&) const = default;
};

class Hud : public Module {
public:
    struct Content {
        std::string fps;
        std::string coordinates;
        std::vector<std::string> modules;
    };

    Hud();

    HudFrame frame(const Content& content) const;
};
