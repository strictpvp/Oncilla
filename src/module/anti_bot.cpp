#include "module/anti_bot.hpp"

AntiBot::AntiBot() : Module("AntiBot", "Keeps AimAssist and ESP from picking up fake players.") {
    settings = {
        Setting::toggle("tab-list", "Must be in the tab list", true),
        Setting::toggle("names", "Must have a valid name", true),
    };
    enabled = true;
}

BotFilter AntiBot::filter() const {
    return {enabled && on("tab-list"), enabled && on("names")};
}
