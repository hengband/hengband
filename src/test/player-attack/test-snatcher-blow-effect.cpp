/*!
 * @file test-snatcher-blow-effect.cpp
 * @date 2026/12/20
 * @brief 憑依術師が憑依先の打撃で攻撃するときの、打撃の効果ごとの性質 (player-attack/snatcher-blow-effect.cpp) のテスト
 *
 * 打撃の効果 (RaceBlowEffectType) から、ダメージの属性と特殊処理が決まることを確かめる。
 */

#include "effect/attribute-types.h"
#include "monster-attack/monster-attack-effect.h"
#include "player-attack/snatcher-blow-effect.h"
#include "util/enum-converter.h"
#include "util/enum-range.h"
#include <doctest/doctest.h>

TEST_CASE("SnatcherBlowEffect::from: elemental effects deal damage of their own attribute")
{
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::ACID).attribute, AttributeType::ACID);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::ELEC).attribute, AttributeType::ELEC);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::FIRE).attribute, AttributeType::FIRE);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::COLD).attribute, AttributeType::COLD);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::POISON).attribute, AttributeType::POIS);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::DISEASE).attribute, AttributeType::POIS);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::UN_BONUS).attribute, AttributeType::DISENCHANT);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::UN_POWER).attribute, AttributeType::DISENCHANT);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::CONFUSE).attribute, AttributeType::CONFUSION);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::TERRIFY).attribute, AttributeType::TURN_ALL);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::PARALYZE).attribute, AttributeType::OLD_SLEEP);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::TIME).attribute, AttributeType::TIME);
    CHECK_EQ(SnatcherBlowEffect::from(RaceBlowEffectType::CHAOS).attribute, AttributeType::CHAOS);
    for (const auto effect_type : { RaceBlowEffectType::EXP_10, RaceBlowEffectType::EXP_20, RaceBlowEffectType::EXP_40, RaceBlowEffectType::EXP_80 }) {
        CHECK_EQ(SnatcherBlowEffect::from(effect_type).attribute, AttributeType::NETHER);
    }

    CHECK_UNARY_FALSE(SnatcherBlowEffect::from(RaceBlowEffectType::FIRE).is_physical());
}

TEST_CASE("SnatcherBlowEffect::from: only plain hits are reduced by AC")
{
    for (const auto effect_type : { RaceBlowEffectType::HURT, RaceBlowEffectType::SUPERHURT, RaceBlowEffectType::STUN, RaceBlowEffectType::INERTIA }) {
        const auto effect = SnatcherBlowEffect::from(effect_type);
        CHECK_UNARY(effect.is_physical());
        CHECK_UNARY(effect.reduced_by_ac);
        CHECK_UNARY_FALSE(effect.no_damage);
    }

    CHECK_UNARY_FALSE(SnatcherBlowEffect::from(RaceBlowEffectType::ACID).reduced_by_ac);
    CHECK_UNARY_FALSE(SnatcherBlowEffect::from(RaceBlowEffectType::BLIND).reduced_by_ac);
}

TEST_CASE("SnatcherBlowEffect::from: blinding and stat draining blows are physical hits that ignore AC")
{
    for (const auto effect_type : { RaceBlowEffectType::BLIND, RaceBlowEffectType::LOSE_STR, RaceBlowEffectType::LOSE_INT, RaceBlowEffectType::LOSE_WIS,
             RaceBlowEffectType::LOSE_DEX, RaceBlowEffectType::LOSE_CON, RaceBlowEffectType::LOSE_CHR, RaceBlowEffectType::LOSE_ALL }) {
        CHECK_EQ(SnatcherBlowEffect::from(effect_type), SnatcherBlowEffect{});
    }
}

TEST_CASE("SnatcherBlowEffect::from: item and gold thieves deal no damage and may steal")
{
    for (const auto effect_type : { RaceBlowEffectType::EAT_ITEM, RaceBlowEffectType::EAT_GOLD }) {
        const auto effect = SnatcherBlowEffect::from(effect_type);
        CHECK_UNARY(effect.steal);
        CHECK_UNARY(effect.no_damage);
    }

    CHECK_UNARY_FALSE(SnatcherBlowEffect::from(RaceBlowEffectType::EAT_FOOD).steal);
}

TEST_CASE("SnatcherBlowEffect::from: shattering causes an earthquake and life drain heals the attacker")
{
    const auto shatter = SnatcherBlowEffect::from(RaceBlowEffectType::SHATTER);
    CHECK_UNARY(shatter.shatter);
    CHECK_UNARY_FALSE(shatter.drain_life);

    const auto drain = SnatcherBlowEffect::from(RaceBlowEffectType::DR_LIFE);
    CHECK_UNARY(drain.drain_life);
    CHECK_EQ(drain.attribute, AttributeType::HYPODYNAMIA);
    CHECK_UNARY_FALSE(drain.shatter);
}

TEST_CASE("SnatcherBlowEffect::from: effects without any damage")
{
    for (const auto effect_type : { RaceBlowEffectType::NONE, RaceBlowEffectType::EAT_FOOD, RaceBlowEffectType::EAT_LITE, RaceBlowEffectType::DR_MANA,
             RaceBlowEffectType::FLAVOR, RaceBlowEffectType::HUNGRY }) {
        CHECK_UNARY(SnatcherBlowEffect::from(effect_type).no_damage);
    }
}

TEST_CASE("SnatcherBlowEffect::from: an effect out of range deals no damage")
{
    CHECK_UNARY(SnatcherBlowEffect::from(RaceBlowEffectType::MAX).no_damage);
    CHECK_UNARY(SnatcherBlowEffect::from(i2enum<RaceBlowEffectType>(-1)).no_damage);
}

TEST_CASE("SnatcherBlowEffect::from: every effect has a consistent combination of flags")
{
    for (const auto effect_type : EnumRange(RaceBlowEffectType::NONE, RaceBlowEffectType::MAX)) {
        const auto effect = SnatcherBlowEffect::from(effect_type);
        CAPTURE(enum2i(effect_type));
        if (effect.steal) {
            CHECK_UNARY(effect.no_damage);
        }

        if (effect.drain_life || effect.shatter) {
            CHECK_UNARY_FALSE(effect.no_damage);
        }
    }
}
