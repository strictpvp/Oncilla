#pragma once

#include "module/modules.hpp"

class Esp : public Module {
public:
    Esp();

    void tick(Context& context) override;
};
