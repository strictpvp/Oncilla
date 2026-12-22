#include "module/aim_assist.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace std::chrono_literals;

namespace {
constexpr double DEGREES = 180 / std::numbers::pi;
// Part of the hitbox, measured from its center, that needs no correction
constexpr double RELAXED_AREA = 0.7;
constexpr double MAX_ERROR = 30;
constexpr double SWITCH_FACTOR = 0.6;
// Keeps a sticky target through knockback and between single clicks
constexpr auto STICKY_TIME = 1s;

enum class Priority {
    Crosshair,
    Distance,
};

double wrap(double degrees) {
    return std::remainder(degrees, 360.0);
}

double clampedDistance(const Vector& eye, const Target& target) {
    double x = std::clamp(eye.x, target.minimum.x, target.maximum.x) - eye.x;
    double y = std::clamp(eye.y, target.minimum.y, target.maximum.y) - eye.y;
    double z = std::clamp(eye.z, target.minimum.z, target.maximum.z) - eye.z;
    return std::hypot(x, y, z);
}

struct Span {
    double center;
    double radius;

    double error() const {
        double slack = std::abs(center) - radius * RELAXED_AREA;
        return slack > 0 ? std::copysign(slack, center) : 0;
    }
};

struct Silhouette {
    Span yaw;
    Span pitch;
};

Silhouette silhouette(const Target& target, const View& view) {
    double centerX = (target.minimum.x + target.maximum.x) / 2 - view.eye.x;
    double centerZ = (target.minimum.z + target.maximum.z) / 2 - view.eye.z;
    double middle = std::atan2(centerZ, centerX) * DEGREES - 90;
    double radius = 0;
    for (double x : {target.minimum.x, target.maximum.x}) {
        for (double z : {target.minimum.z, target.maximum.z}) {
            double corner = std::atan2(z - view.eye.z, x - view.eye.x) * DEGREES - 90;
            radius = std::max(radius, std::abs(wrap(corner - middle)));
        }
    }
    double distance = std::hypot(centerX, centerZ);
    double top = -std::atan2(target.maximum.y - view.eye.y, distance) * DEGREES;
    double bottom = -std::atan2(target.minimum.y - view.eye.y, distance) * DEGREES;
    return {{wrap(middle - view.yaw), radius}, {(top + bottom) / 2 - view.pitch, (bottom - top) / 2}};
}
}

AimAssist::AimAssist() : Module("AimAssist", "Pulls your crosshair toward a nearby player and lets go once it is on the hitbox.") {
    settings = {
        Setting::number("strength", "Strength", 35, 1, 100, 1, "%"),
        Setting::number("vertical", "Vertical pull", 50, 0, 100, 5, "%"),
        Setting::number("angle", "Max angle", 60, 5, 180, 5, "°"),
        Setting::number("reach", "Max distance", 4.5, 2, 8, 0.5, "blocks"),
        Setting::choice("priority", "Target by", static_cast<int>(Priority::Crosshair), {"Crosshair", "Distance"}),
        Setting::toggle("hold", "Only while holding the button", true),
        Setting::toggle("sticky", "Sticky target", false),
        Setting::toggle("mobs", "Include mobs", false),
    };
}

// Exact solution of a critically damped spring, so the motion is the same at any update rate
int AimAssist::Axis::advance(double error, double stiffness, double seconds, double step) {
    double start = std::clamp(error - pending, -MAX_ERROR, MAX_ERROR);
    double slope = stiffness * start - velocity;
    double decay = std::exp(-stiffness * seconds);
    double remaining = (start + slope * seconds) * decay;
    velocity = stiffness * remaining - slope * decay;
    pending += start - remaining;
    // Real mouse input only ever turns by multiples of this step
    int steps = static_cast<int>(pending / step);
    pending -= steps * step;
    return steps;
}

std::string AimAssist::info() const {
    return targetName;
}

void AimAssist::reset(Context& context) {
    if (!on("sticky") || context.now - lastSeen >= STICKY_TIME) {
        targetId.reset();
        targetName.clear();
    }
    yaw = {};
    pitch = {};
}

std::optional<AimAssist::Offset> AimAssist::select(const std::vector<Target>& targets, const View& view, std::chrono::steady_clock::time_point now) {
    bool locked = on("sticky") && targetId && now - lastSeen < STICKY_TIME && std::ranges::find(targets, *targetId, &Target::id) != targets.end();
    std::optional<Offset> best;
    std::optional<int> bestId;
    std::string bestName;
    double bestScore = 0;
    for (const Target& target : targets) {
        if (locked && target.id != *targetId) continue;
        double distance = clampedDistance(view.eye, target);
        if (distance > number("reach") || distance < 0.3) continue;
        Silhouette shape = silhouette(target, view);
        double angle = std::hypot(shape.yaw.center, shape.pitch.center);
        if (angle > number("angle")) continue;
        double score = choice<Priority>("priority") == Priority::Distance ? distance : angle;
        if (targetId == target.id) score *= SWITCH_FACTOR;
        if (best && score >= bestScore) continue;
        best = {shape.yaw.error(), shape.pitch.error()};
        bestId = target.id;
        bestName = target.name.empty() && on("mobs") ? "Mob" : target.name;
        bestScore = score;
    }
    if (best) lastSeen = now;
    if (best || !locked) {
        targetId = bestId;
        targetName = bestName;
    }
    return best;
}

void AimAssist::tick(Context& context) {
    auto passed = context.now - lastUpdate;
    if (passed < 8ms) return;
    lastUpdate = context.now;
    double seconds = std::min(std::chrono::duration<double>(passed).count(), 0.05);

    Game& game = context.game;
    bool active = !on("hold") || context.mouse.left;
    auto view = active ? game.view() : std::nullopt;
    auto offset = view ? select(game.targets({context.bots, on("mobs")}), *view, context.now) : std::nullopt;
    auto step = game.mouseStep();
    if (!offset || !step) {
        reset(context);
        return;
    }

    double stiffness = 2.5 * std::pow(10, number("strength") / 100);
    int yawSteps = yaw.advance(offset->yaw, stiffness, seconds, *step);
    int pitchSteps = pitch.advance(offset->pitch * number("vertical") / 100, stiffness, seconds, *step);
    if (!yawSteps && !pitchSteps) return;
    context.writes.push_back([&game, yawSteps, pitchSteps] {
        game.turn(yawSteps, pitchSteps);
    });
}
