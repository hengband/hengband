/*!
 * @file effect-monster.h
 * @brief 魔法によるモンスターへの効果まとめの定義
 */

#pragma once

#include "effect/attribute-types.h"
#include "system/angband.h"
#include <tl/optional.hpp>

class CapturedMonsterType;
class FallOffHorseEffect;
class PlayerType;

//! 魔法がモンスターに及ぼした効果の結果
struct MonsterEffectResult {
    bool obvious = false; //!< 何か一つでも効力があったか
    int lost_hp = 0; //!< 効果のダメージでモンスターが失ったHP
};

MonsterEffectResult affect_monster(PlayerType *player_ptr, MONSTER_IDX src_idx, POSITION r, POSITION y, POSITION x, int dam, AttributeType typ, BIT_FLAGS flag, bool see_s_msg, tl::optional<CapturedMonsterType *> cap_mon_ptr = tl::nullopt, FallOffHorseEffect *fall_off_horse_effect = nullptr);
