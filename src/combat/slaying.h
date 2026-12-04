#pragma once

#include "system/angband.h"

#include "combat/combat-options-type.h"
#include "effect/attribute-types.h"
#include "monster-race/race-kind-flags.h"
#include "object-enchant/tr-flags.h"
#include <tl/optional.hpp>

class MonsterEntity;
class ItemEntity;
class PlayerType;

//! スレイ・ブランドの倍率をどの攻撃のものにするか
enum class SlayingAttackType {
    MELEE, //!< 打撃と投擲
    SHOT, //!< 射撃 (弾・矢・ボルト)
};

MULTIPLY mult_slaying(PlayerType *player_ptr, MULTIPLY mult, const TrFlags &flags, const MonsterEntity &monster, SlayingAttackType attack_type);
MULTIPLY mult_brand(PlayerType *player_ptr, MULTIPLY mult, const TrFlags &flags, const MonsterEntity &monster, SlayingAttackType attack_type);
tl::optional<MULTIPLY> get_slay_multiplier(const TrFlags &flags, MonsterKindType kind, SlayingAttackType attack_type);
MULTIPLY get_brand_multiplier(SlayingAttackType attack_type);
MULTIPLY get_hurt_brand_multiplier(SlayingAttackType attack_type);
int calc_attack_damage_with_slay(PlayerType *player_ptr, ItemEntity *o_ptr, int tdam, const MonsterEntity &monster, combat_options mode, bool thrown);
AttributeFlags melee_attribute(PlayerType *player_ptr, ItemEntity *o_ptr, combat_options mode);
