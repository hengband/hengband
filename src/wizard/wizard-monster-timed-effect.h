/*!
 * @file wizard-monster-timed-effect.h
 * @brief デバッグコマンドからモンスターへ時限効果を付ける
 */

#pragma once

#include "monster/monster-timed-effects.h"
#include <string>
#include <string_view>

class FloorType;
class PlayerType;

class MonsterTimedEffectGrant {
public:
    static short apply(FloorType &floor, int m_idx, MonsterTimedEffect effect, int turns);
};

class MonsterTimedEffectMessage {
public:
    static std::string format(std::string_view monster_name, MonsterTimedEffect effect, int turns);
};

void grant_monster_timed_effect(PlayerType *player_ptr, MonsterTimedEffect effect, bool clears);
