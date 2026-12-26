#pragma once

#include "player/special-defense-types.h"
#include "system/angband.h"

#include <vector>

struct blow_stance {
    concptr desc; /* A verbose stance description */
    int min_level; /* Minimum level to use */
    concptr info;
};

extern const std::vector<blow_stance> monk_stances;
extern const std::vector<blow_stance> samurai_stances;
