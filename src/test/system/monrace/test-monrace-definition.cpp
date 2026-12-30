/*!
 * @file test-monrace-definition.cpp
 * @brief モンスター種族定義 (MonraceDefinition) のテスト
 *
 * 調査 (MonraceService::probe_lore()) で思い出にオーラが記録されること、
 * 闘技場の強さ (calc_power()) が大きな値でもあふれないこと、
 * テレポートが必ず効かないかの判定 (is_teleport_immune())、
 * 魔法などへの抵抗 (try_saving_throw()) が必ず失敗・成功する範囲を検証する。
 */

#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-service.h"
#include "test/scoped-rng.h"
#include "test/system/monrace-list-test-access.h"
#include "test/system/monrace-records-test-access.h"

#include <doctest/doctest.h>

namespace {
constexpr auto probed_monrace_id = static_cast<MonraceId>(1);

MonraceDefinition &emplace_probed_monrace()
{
    return MonraceList::get_instance().emplace(probed_monrace_id);
}

constexpr auto SAVING_THROW_TRIALS = 200;

/*!
 * @brief 魔法などへの抵抗を繰り返し判定し、抵抗した回数を数える
 * @param level 種族のレベル
 * @param power 効果の強さ
 * @return SAVING_THROW_TRIALS 回のうち抵抗した回数
 */
int count_resistances(int level, int power)
{
    MonraceDefinition monrace;
    monrace.level = level;
    auto count = 0;
    for (auto i = 0; i < SAVING_THROW_TRIALS; i++) {
        count += monrace.try_saving_throw(power) ? 1 : 0;
    }

    return count;
}
}

TEST_CASE("MonraceService::probe_lore() records auras")
{
    test::MonraceListTestAccess monraces;
    test::MonraceRecordsTestAccess records;
    auto &monrace = emplace_probed_monrace();
    monrace.aura_flags.set(MonsterAuraType::FIRE).set(MonsterAuraType::ELEC);

    CHECK_UNARY(MonraceService::probe_lore(probed_monrace_id).has_value());
    CHECK_EQ(MonraceRecords::get_instance().get_record(probed_monrace_id).get_known_auras(), monrace.aura_flags);
}

TEST_CASE("MonraceService::probe_lore() reports unknown auras as new information")
{
    test::MonraceListTestAccess monraces;
    test::MonraceRecordsTestAccess records;
    auto &monrace = emplace_probed_monrace();
    monrace.aura_flags.set(MonsterAuraType::COLD);
    (void)MonraceService::probe_lore(probed_monrace_id);

    SUBCASE("nothing is new after probing once")
    {
        CHECK_UNARY_FALSE(MonraceService::probe_lore(probed_monrace_id).has_value());
    }

    SUBCASE("an aura unknown to the lore is new")
    {
        MonraceRecords::get_instance().get_record(probed_monrace_id).clear_known_auras();
        CHECK_UNARY(MonraceService::probe_lore(probed_monrace_id).has_value());
        CHECK_UNARY(MonraceRecords::get_instance().get_record(probed_monrace_id).has_known_aura(MonsterAuraType::COLD));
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

TEST_CASE("MonraceDefinition::try_saving_throw() always fails or succeeds outside the random range")
{
    const auto restore_rng = test::scoped_rng();

    SUBCASE("a race of level 11 never resists even a weak power")
    {
        CHECK_EQ(count_resistances(11, -5), 0);
        CHECK_EQ(count_resistances(11, 11), 0);
        CHECK_EQ(count_resistances(11, 100), 0);
    }

    SUBCASE("a race of level 12 always resists a power of 11 or lower")
    {
        CHECK_EQ(count_resistances(12, -5), SAVING_THROW_TRIALS);
        CHECK_EQ(count_resistances(12, 11), SAVING_THROW_TRIALS);
    }

    SUBCASE("a race whose level is higher than the power always resists")
    {
        CHECK_EQ(count_resistances(51, 50), SAVING_THROW_TRIALS);
    }

    SUBCASE("a race whose level equals the power sometimes fails and sometimes resists")
    {
        const auto resistances = count_resistances(20, 20);
        CHECK_GT(resistances, 0);
        CHECK_LT(resistances, SAVING_THROW_TRIALS);
    }
}
