/*!
 * @file snatcher-blow-effect.h
 * @date 2026/12/20
 * @brief 憑依術師が憑依先の打撃で攻撃するときの、打撃の効果ごとの性質
 * @details 打撃の効果 (RaceBlowEffectType) から、ダメージの属性と特殊処理が決まる。
 */

#pragma once

#include "effect/attribute-types.h"

enum class RaceBlowEffectType;

struct SnatcherBlowEffect {
    AttributeType attribute = AttributeType::MISSILE; //!< ダメージの属性。MISSILE は物理打撃
    bool reduced_by_ac = false; //!< ACによりダメージが軽減されるか
    bool drain_life = false; //!< 生命力吸収で自分のHPを回復するか
    bool shatter = false; //!< 地震を起こすか
    bool steal = false; //!< 盗んで逃げることがあるか
    bool no_damage = false; //!< ダメージを与えないか

    static SnatcherBlowEffect from(RaceBlowEffectType effect_type);

    bool operator==(const SnatcherBlowEffect &other) const = default;
    bool is_physical() const;
};
