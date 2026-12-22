#include "module/esp.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double NEAR_PLANE = 0.05;
constexpr float FULL_HEALTH = 20;

struct Projected {
    double x;
    double y;
};

// OpenGL matrices are column-major. The result is a fraction of the game area with y pointing down
std::optional<Projected> project(const Camera& camera, const Vector& point) {
    const auto& view = camera.modelView;
    const auto& projection = camera.projection;
    double eye[4];
    for (int row = 0; row < 4; row++) {
        eye[row] = view[row] * point.x + view[4 + row] * point.y + view[8 + row] * point.z + view[12 + row];
    }
    double clip[4];
    for (int row = 0; row < 4; row++) {
        clip[row] = projection[row] * eye[0] + projection[4 + row] * eye[1] + projection[8 + row] * eye[2] + projection[12 + row] * eye[3];
    }
    if (!(clip[3] > NEAR_PLANE)) return std::nullopt;
    return Projected{(clip[0] / clip[3] + 1) / 2, (1 - clip[1] / clip[3]) / 2};
}
}

Esp::Esp() : Module("ESP", "Draws boxes around players, also through walls.") {
    settings = {
        Setting::choice("style", "Box style", 0, {"Full", "Corners"}),
        Setting::number("range", "Max distance", 64, 8, 256, 8, "blocks"),
        Setting::number("width", "Line width", 1.5, 1, 4, 0.5, "px"),
        Setting::color("color", "Color", 0xff7a1a),
        Setting::toggle("names", "Names", true),
        Setting::toggle("distance", "Distance", true),
        Setting::toggle("health", "Health", true),
        Setting::toggle("mobs", "Include mobs", false),
    };
    runsInScreens = true;
}

void Esp::tick(Context& context) {
    auto camera = context.game.camera();
    if (!camera) return;
    context.esp.corners = number("style") > 0;
    context.esp.width = number("width");
    context.esp.color = static_cast<std::uint32_t>(number("color"));

    for (const Target& target : context.game.targets({context.bots, on("mobs"), on("health")})) {
        // Entities are drawn between their last two tick positions
        double behind = 1 - camera->partialTicks;
        Vector offset{
            -camera->origin.x - target.motion.x * behind,
            -camera->origin.y - target.motion.y * behind,
            -camera->origin.z - target.motion.z * behind,
        };
        double distance = std::hypot((target.minimum.x + target.maximum.x) / 2 + offset.x, target.minimum.y + offset.y, (target.minimum.z + target.maximum.z) / 2 + offset.z);
        if (distance > number("range")) continue;

        constexpr double LIMIT = std::numeric_limits<double>::max();
        EspFrame::Box box{LIMIT, LIMIT, -LIMIT, -LIMIT, {}, -1};
        bool visible = true;
        for (double x : {target.minimum.x, target.maximum.x}) {
            for (double y : {target.minimum.y, target.maximum.y}) {
                for (double z : {target.minimum.z, target.maximum.z}) {
                    auto corner = project(*camera, {x + offset.x, y + offset.y, z + offset.z});
                    if (!corner) {
                        visible = false;
                        continue;
                    }
                    box.left = std::min(box.left, corner->x);
                    box.top = std::min(box.top, corner->y);
                    box.right = std::max(box.right, corner->x);
                    box.bottom = std::max(box.bottom, corner->y);
                }
            }
        }
        if (!visible || box.right < 0 || box.left > 1 || box.bottom < 0 || box.top > 1) continue;

        if (on("names")) box.label = target.name;
        if (on("distance")) box.label += (box.label.empty() ? "" : " ") + std::to_string(std::lround(distance)) + "m";
        if (on("health")) box.health = std::clamp(target.health / FULL_HEALTH, 0.0F, 1.0F);
        context.esp.boxes.push_back(std::move(box));
    }
}
