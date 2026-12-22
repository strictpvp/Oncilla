#include "module/auto_tool.hpp"

namespace {
double miningSpeed(const Tool& tool, BlockType block) {
    switch (tool.type) {
        case ToolType::Pickaxe:
            // Gold is the fastest but drops nothing from most ores, so it ranks like wood
            return block == BlockType::Stone ? (tool.speed >= 12 ? 2 : tool.speed) : 1;
        case ToolType::Axe:
            return block == BlockType::Wood ? tool.speed : 1;
        case ToolType::Shovel:
            return block == BlockType::Soil ? tool.speed : 1;
        case ToolType::Shears:
            return block == BlockType::Leaves || block == BlockType::Web ? 15 : block == BlockType::Wool ? 5 : 1;
        case ToolType::Sword:
            return block == BlockType::Web ? 15 : block == BlockType::Leaves ? 1.5 : 1;
        default:
            return 1;
    }
}
}

AutoTool::AutoTool() : Module("AutoTool", "Switches to the fastest tool in your hotbar while you mine.") {
    settings = {
        Setting::number("delay", "Delay before switching", 50, 0, 500, 10, "ms"),
        Setting::toggle("sneak", "Only while sneaking", false),
        Setting::toggle("swap-back", "Switch back afterwards", true),
    };
}

void AutoTool::reset(Context&) {
    mining.reset();
    swap.reset();
}

std::optional<int> AutoTool::bestSlot(const Game& game, const BlockPosition& block) const {
    int best = game.selectedSlot();
    auto type = game.blockType(block);
    if (best < 0 || !type) return std::nullopt;
    auto tools = game.hotbar();
    for (int slot = 0; slot < static_cast<int>(tools.size()); slot++) {
        if (miningSpeed(tools[slot], *type) > miningSpeed(tools[best], *type)) best = slot;
    }
    return best;
}

void AutoTool::restore(Context& context) {
    if (swap && on("swap-back") && context.game.selectedSlot() == swap->to) {
        context.writes.push_back([&game = context.game, slot = swap->from] {
            game.selectSlot(slot);
        });
    }
    swap.reset();
}

void AutoTool::tick(Context& context) {
    const Game& game = context.game;
    if (!context.mouse.left || (on("sneak") && !game.held(FieldId::SneakKey))) {
        mining.reset();
        restore(context);
        return;
    }
    auto block = game.hitBlock();
    if (block != mining) {
        mining = block;
        since = context.now;
        wanted.reset();
        handled = false;
    }
    if (!mining || handled || context.now - since < std::chrono::milliseconds(static_cast<int>(number("delay")))) return;

    // Reads and writes can fail during a GC, so keep trying until the slot has really changed
    int current = game.selectedSlot();
    if (!wanted) wanted = bestSlot(game, *mining);
    if (!wanted || current < 0) return;
    if (*wanted == current) {
        handled = true;
        return;
    }
    if (!swap || swap->to != *wanted) swap = Swap{swap && swap->to == current ? swap->from : current, *wanted};
    context.writes.push_back([&game, slot = *wanted] {
        game.selectSlot(slot);
    });
}
