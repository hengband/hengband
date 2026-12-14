/*!
 * @file test-monrace-record-knowledge.cpp
 * @brief プレイ中に知ったモンスター種族のフラグのテスト
 *
 * 1つ覚える、まとめて覚える、上書きする、定義にあるものだけ残す、
 * 全部消すことを検証する。
 */

#include "system/monrace/monrace-record.h"

#include <doctest/doctest.h>

TEST_CASE("MonraceRecord remembers one known resistance without dropping another")
{
    MonraceRecord record;
    record.learn_resistance(MonsterResistanceType::RESIST_FIRE);
    record.learn_resistance(MonsterResistanceType::RESIST_COLD);

    CHECK_UNARY(record.has_known_resistance(MonsterResistanceType::RESIST_FIRE));
    CHECK_UNARY(record.has_known_resistance(MonsterResistanceType::RESIST_COLD));
    CHECK_UNARY(record.has_any_known_resistances());
    CHECK_UNARY_FALSE(record.has_known_resistance(MonsterResistanceType::RESIST_ACID));
}

TEST_CASE("MonraceRecord::learn_abilities() adds flags and set_known_abilities() replaces them")
{
    MonraceRecord record;
    record.learn_ability(MonsterAbilityType::SHRIEK);
    EnumClassFlagGroup<MonsterAbilityType> added;
    added.set(MonsterAbilityType::BR_FIRE);
    record.learn_abilities(added);

    CHECK_UNARY(record.has_known_ability(MonsterAbilityType::SHRIEK));
    CHECK_UNARY(record.has_known_ability(MonsterAbilityType::BR_FIRE));

    EnumClassFlagGroup<MonsterAbilityType> replacement;
    replacement.set(MonsterAbilityType::BR_COLD);
    record.set_known_abilities(replacement);

    CHECK_UNARY_FALSE(record.has_known_ability(MonsterAbilityType::SHRIEK));
    CHECK_UNARY(record.has_known_ability(MonsterAbilityType::BR_COLD));
}

TEST_CASE("MonraceRecord::retain_known_resistances() keeps only flags in the mask")
{
    MonraceRecord record;
    record.learn_resistance(MonsterResistanceType::RESIST_FIRE);
    record.learn_resistance(MonsterResistanceType::RESIST_COLD);
    EnumClassFlagGroup<MonsterResistanceType> mask;
    mask.set(MonsterResistanceType::RESIST_FIRE);
    record.retain_known_resistances(mask);

    CHECK_UNARY(record.has_known_resistance(MonsterResistanceType::RESIST_FIRE));
    CHECK_UNARY_FALSE(record.has_known_resistance(MonsterResistanceType::RESIST_COLD));
}

TEST_CASE("MonraceRecord::clear_known_resistances() and reset_all() forget known flags")
{
    MonraceRecord record;
    record.learn_resistance(MonsterResistanceType::RESIST_FIRE);
    record.clear_known_resistances();
    CHECK_UNARY_FALSE(record.has_any_known_resistances());

    record.learn_resistance(MonsterResistanceType::RESIST_FIRE);
    record.reset_all();
    CHECK_UNARY_FALSE(record.has_any_known_resistances());
}
