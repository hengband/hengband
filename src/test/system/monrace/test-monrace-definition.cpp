/*!
 * @file test-monrace-definition.cpp
 * @brief モンスター種族定義 (MonraceDefinition) のテスト
 *
 * 調査 (probe_lore()) で思い出にオーラが記録されること、
 * 闘技場の強さ (calc_power()) が大きな値でもあふれないこと、
 * テレポートが必ず効かないかの判定 (is_teleport_immune())、
 * 撃破レベルと撃破時刻を消すこと (clear_defeat()) を検証する。
 */

#include "system/monrace/monrace-definition.h"

#include <doctest/doctest.h>

TEST_CASE("MonraceDefinition::probe_lore() records auras")
{
    MonraceDefinition monrace;
    monrace.aura_flags.set(MonsterAuraType::FIRE).set(MonsterAuraType::ELEC);

    CHECK_UNARY(monrace.probe_lore().has_value());
    CHECK_EQ(monrace.r_aura_flags, monrace.aura_flags);
}

TEST_CASE("MonraceDefinition::probe_lore() reports unknown auras as new information")
{
    MonraceDefinition monrace;
    monrace.aura_flags.set(MonsterAuraType::COLD);
    (void)monrace.probe_lore();

    SUBCASE("nothing is new after probing once")
    {
        CHECK_UNARY_FALSE(monrace.probe_lore().has_value());
    }

    SUBCASE("an aura unknown to the lore is new")
    {
        monrace.r_aura_flags.clear();
        CHECK_UNARY(monrace.probe_lore().has_value());
        CHECK_UNARY(monrace.r_aura_flags.has(MonsterAuraType::COLD));
    }
}

namespace {
/*!
 * @brief 同梱の「メタルバブル」と同じ値で強さを計算するモンスター種族を作る
 * @details 3d2・レベル80・加速+80・全属性耐性で、闘技場の強さは430万になる。
 */
MonraceDefinition make_metal_babble_like()
{
    MonraceDefinition monrace;
    monrace.hit_dice = Dice(3, 2);
    monrace.level = 80;
    monrace.speed = 190;
    monrace.resistance_flags.set(MonsterResistanceType::RESIST_ALL);
    return monrace;
}
}

TEST_CASE("MonraceDefinition::calc_power() keeps the value without odds correction")
{
    const auto monrace = make_metal_babble_like();
    CHECK_EQ(monrace.calc_power(), 4300000);
}

TEST_CASE("MonraceDefinition::calc_power() does not overflow with a large odds correction")
{
    auto monrace = make_metal_babble_like();

    SUBCASE("a ratio that kept within int before")
    {
        monrace.arena_ratio = 150;
        CHECK_EQ(monrace.calc_power(), 6450000);
    }

    SUBCASE("the smallest ratio that overflowed int before")
    {
        monrace.arena_ratio = 500;
        CHECK_EQ(monrace.calc_power(), 21500000);
    }

    SUBCASE("the largest ratio accepted by the reader")
    {
        monrace.arena_ratio = 1000;
        CHECK_EQ(monrace.calc_power(), 43000000);
    }
}

TEST_CASE("MonraceDefinition::is_teleport_immune() requires teleport resistance and either uniqueness or resistance to all")
{
    MonraceDefinition monrace;
    EnumClassFlagGroup<MonsterResistanceType> flags;
    CHECK_UNARY_FALSE(monrace.is_teleport_immune(flags));

    flags.set(MonsterResistanceType::RESIST_TELEPORT);
    CHECK_UNARY_FALSE(monrace.is_teleport_immune(flags));

    flags.set(MonsterResistanceType::RESIST_ALL);
    CHECK_UNARY(monrace.is_teleport_immune(flags));

    flags.reset(MonsterResistanceType::RESIST_ALL);
    monrace.kind_flags.set(MonsterKindType::UNIQUE);
    CHECK_UNARY(monrace.is_teleport_immune(flags));

    flags.reset(MonsterResistanceType::RESIST_TELEPORT);
    CHECK_UNARY_FALSE(monrace.is_teleport_immune(flags));
}

TEST_CASE("MonraceDefinition::is_teleport_immune() uses the given flags instead of the race's flags")
{
    MonraceDefinition monrace;
    monrace.resistance_flags.set({ MonsterResistanceType::RESIST_TELEPORT, MonsterResistanceType::RESIST_ALL });
    EnumClassFlagGroup<MonsterResistanceType> known_flags;
    known_flags.set(MonsterResistanceType::RESIST_TELEPORT);
    CHECK_UNARY_FALSE(monrace.is_teleport_immune(known_flags));
    CHECK_UNARY(monrace.is_teleport_immune(monrace.resistance_flags));
}

TEST_CASE("MonraceDefinition::clear_defeat() clears the recorded level and time")
{
    MonraceDefinition monrace;
    monrace.defeat_level = PLAYER_LEVEL{ 25 };
    monrace.defeat_time = REAL_TIME{ 3661 };

    monrace.clear_defeat();

    CHECK_EQ(monrace.defeat_level, 0);
    CHECK_EQ(monrace.defeat_time, 0);
}
