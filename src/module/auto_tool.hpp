#pragma once

#include "module/modules.hpp"

#include <optional>

class AutoTool : public Module {
public:
    AutoTool();

    void tick(Context& context) override;
    void reset(Context& context) override;

private:
    struct Swap {
        int from;
        int to;
    };

    std::optional<int> bestSlot(const Game& game, const BlockPosition& block) const;
    void restore(Context& context);

    std::optional<BlockPosition> mining;
    std::chrono::steady_clock::time_point since{};
    std::optional<int> wanted;
    bool handled = false;
    std::optional<Swap> swap;
};
