#pragma once

#include "monster-race/race-ability-flags.h"
#include "monster/smart-learn-types.h"
#include "util/flag-group.h"
#include <memory>

// Monster Spell Remover.
class MonraceDefinition;
class FloorType;
class PlayerType;
struct msr_type {
    msr_type(const FloorType &floor, short m_idx, const EnumClassFlagGroup<MonsterAbilityType> &ability_flags);
    std::shared_ptr<const MonraceDefinition> monrace;
    EnumClassFlagGroup<MonsterAbilityType> ability_flags;
    EnumClassFlagGroup<MonsterSmartLearnType> smart_flags{};
};

bool int_outof(const MonraceDefinition &monrace, int prob);
