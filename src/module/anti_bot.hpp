#pragma once

#include "module/modules.hpp"

class AntiBot : public Module {
public:
    AntiBot();

    BotFilter filter() const;
};
