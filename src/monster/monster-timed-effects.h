/*!
 * @file monster-timed-effects.h
 * @date 2026/12/08
 * @author Hourier
 * @brief モンスターの時限効果の種類と、残りターンの上限
 */

#pragma once

#include "util/enum-range.h"
#include <flat_map>
#include <map>
#include <string>

enum class MonsterTimedEffect : int {
    SLEEP = 0,
    FAST = 1,
    SLOW = 2,
    STUN = 3,
    CONFUSION = 4,
    FEAR = 5,
    INVULNERABILITY = 6,
    MAX = 7,
};

constexpr auto MONSTER_TIMED_EFFECT_RANGE = EnumRange<MonsterTimedEffect>(MonsterTimedEffect::SLEEP, MonsterTimedEffect::MAX);

/*!
 * @brief 時限効果ごとの残りターンの上限
 * @details 睡眠だけ長く、それ以外は同じ上限である。設定時にこの値へ切り詰める。
 */
inline const std::flat_map<MonsterTimedEffect, int> MONSTER_TIMED_EFFECT_MAX_TURNS{
    { MonsterTimedEffect::SLEEP, 10000 },
    { MonsterTimedEffect::FAST, 200 },
    { MonsterTimedEffect::SLOW, 200 },
    { MonsterTimedEffect::STUN, 200 },
    { MonsterTimedEffect::CONFUSION, 200 },
    { MonsterTimedEffect::FEAR, 200 },
    { MonsterTimedEffect::INVULNERABILITY, 200 },
};

extern const std::map<MonsterTimedEffect, std::string> effect_type_to_label;
