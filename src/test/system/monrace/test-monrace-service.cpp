/*!
 * @file test-monrace-service.cpp
 * @brief 種族定義と、プレイ中の記録・存在数を組み合わせる処理のテスト
 *
 * 落とし物の最大と上質な品を覚えること、打撃を見た回数で威力を知ること、
 * 残せる数の初期値、撃破の表示、生成可否、悪夢への出現を検証する。
 */

#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-service.h"
#include "system/player/player-level.h"
#include "system/system-variables.h"
#include "test/system/monrace-list-test-access.h"
#include "test/system/monrace-records-test-access.h"
#include "util/dice.h"

#include <doctest/doctest.h>

namespace {
constexpr auto service_monrace_id = static_cast<MonraceId>(1);
}

TEST_CASE("MonraceService::make_lore_treasure() records the largest drop and good drops")
{
    test::MonraceListTestAccess monraces;
    test::MonraceRecordsTestAccess records;
    auto &monrace = MonraceList::get_instance().emplace(service_monrace_id);
    monrace.drop_flags.set(MonsterDropType::DROP_GOOD);

    MonraceService::make_lore_treasure(service_monrace_id, 2, 3);
    MonraceService::make_lore_treasure(service_monrace_id, 1, 5);

    const auto &record = MonraceRecords::get_instance().get_record(service_monrace_id);
    CHECK_EQ(record.get_most_items_dropped(), 2);
    CHECK_EQ(record.get_most_gold_dropped(), 5);
    CHECK_UNARY(record.has_known_drop(MonsterDropType::DROP_GOOD));
    CHECK_UNARY_FALSE(record.has_known_drop(MonsterDropType::DROP_GREAT));
}

TEST_CASE("MonraceService::is_blow_damage_known() depends on seen blows and uniqueness")
{
    test::MonraceListTestAccess monraces;
    test::MonraceRecordsTestAccess records;
    auto &monrace = MonraceList::get_instance().emplace(service_monrace_id);
    monrace.blows[0].damage_dice = Dice(1, 1);

    CHECK_UNARY_FALSE(MonraceService::is_blow_damage_known(service_monrace_id, 0));

    auto &record = MonraceRecords::get_instance().get_record(service_monrace_id);
    record.set_seen_blows_count(0, 11);
    CHECK_UNARY_FALSE(MonraceService::is_blow_damage_known(service_monrace_id, 0));

    monrace.kind_flags.set(MonsterKindType::UNIQUE);
    CHECK_UNARY(MonraceService::is_blow_damage_known(service_monrace_id, 0));

    monrace.kind_flags.reset(MonsterKindType::UNIQUE);
    record.set_seen_blows_count(0, 21);
    CHECK_UNARY(MonraceService::is_blow_damage_known(service_monrace_id, 0));
}

TEST_CASE("MonraceService::reset_max_number() chooses the initial maximum from the race rules")
{
    test::MonraceListTestAccess monraces;
    auto &monrace = MonraceList::get_instance().emplace(service_monrace_id);
    auto &population = MonracePopulations::get_instance().get_population(service_monrace_id);

    population.set_max_number(9);
    MonraceService::reset_max_number(service_monrace_id);
    CHECK_EQ(population.get_max_number(), 100);

    monrace.kind_flags.set(MonsterKindType::UNIQUE);
    MonraceService::reset_max_number(service_monrace_id);
    CHECK_EQ(population.get_max_number(), MAX_UNIQUE_NUM);

    monrace.population_flags.set(MonsterPopulationType::NAZGUL);
    MonraceService::reset_max_number(service_monrace_id);
    CHECK_EQ(population.get_max_number(), MAX_UNIQUE_NUM);

    monrace.kind_flags.reset(MonsterKindType::UNIQUE);
    MonraceService::reset_max_number(service_monrace_id);
    CHECK_EQ(population.get_max_number(), MAX_NAZGUL_NUM);

    monrace.population_flags.clear();
    monrace.population_flags.set(MonsterPopulationType::ONLY_ONE);
    MonraceService::reset_max_number(service_monrace_id);
    CHECK_EQ(population.get_max_number(), MAX_UNIQUE_NUM);

    monrace.population_flags.clear();
    monrace.population_flags.set(MonsterPopulationType::BUNBUN_STRIKER);
    MonraceService::reset_max_number(service_monrace_id);
    CHECK_EQ(population.get_max_number(), MAX_BUNBUN_NUM);
}

TEST_CASE("MonraceService::is_dead_unique() tells a dead unique from a living one")
{
    test::MonraceListTestAccess monraces;
    auto &monrace = MonraceList::get_instance().emplace(service_monrace_id);
    monrace.kind_flags.set(MonsterKindType::UNIQUE);
    auto &population = MonracePopulations::get_instance().get_population(service_monrace_id);
    population.set_max_number(MAX_UNIQUE_NUM);
    CHECK_UNARY_FALSE(MonraceService::is_dead_unique(service_monrace_id));

    population.kill_unique();
    CHECK_UNARY(MonraceService::is_dead_unique(service_monrace_id));

    monrace.kind_flags.reset(MonsterKindType::UNIQUE);
    CHECK_UNARY_FALSE(MonraceService::is_dead_unique(service_monrace_id));
}

TEST_CASE("MonraceService::should_display() shows living and dead uniques, except arena monsters")
{
    test::MonraceListTestAccess monraces;
    auto &monrace = MonraceList::get_instance().emplace(service_monrace_id);
    auto &population = MonracePopulations::get_instance().get_population(service_monrace_id);
    population.set_max_number(MAX_UNIQUE_NUM);
    CHECK_UNARY_FALSE(MonraceService::should_display(service_monrace_id, true));

    monrace.kind_flags.set(MonsterKindType::UNIQUE);
    monrace.rarity = 1;
    CHECK_UNARY(MonraceService::should_display(service_monrace_id, true));
    CHECK_UNARY_FALSE(MonraceService::should_display(service_monrace_id, false));

    population.kill_unique();
    CHECK_UNARY_FALSE(MonraceService::should_display(service_monrace_id, true));
    CHECK_UNARY(MonraceService::should_display(service_monrace_id, false));

    population.set_max_number(MAX_UNIQUE_NUM);
    monrace.rarity = 255;
    CHECK_UNARY_FALSE(MonraceService::should_display(service_monrace_id, true));
    CHECK_UNARY_FALSE(MonraceService::should_display(service_monrace_id, false));

    monrace.misc_flags.set(MonsterMiscType::QUESTOR);
    CHECK_UNARY(MonraceService::should_display(service_monrace_id, true));
}

TEST_CASE("MonraceService::can_generate() reads the current and remaining counts")
{
    test::MonraceListTestAccess monraces;
    auto &monrace = MonraceList::get_instance().emplace(service_monrace_id);
    auto &population = MonracePopulations::get_instance().get_population(service_monrace_id);
    population.set_current_number(100);
    population.set_max_number(100);
    CHECK_UNARY(MonraceService::can_generate(service_monrace_id));

    monrace.kind_flags.set(MonsterKindType::UNIQUE);
    population.set_current_number(0);
    population.set_max_number(1);
    CHECK_UNARY(MonraceService::can_generate(service_monrace_id));

    population.set_current_number(1);
    CHECK_UNARY_FALSE(MonraceService::can_generate(service_monrace_id));

    monrace.kind_flags.reset(MonsterKindType::UNIQUE);
    monrace.population_flags.set(MonsterPopulationType::NAZGUL);
    population.set_current_number(4);
    population.set_max_number(5);
    CHECK_UNARY(MonraceService::can_generate(service_monrace_id));

    population.set_current_number(5);
    CHECK_UNARY_FALSE(MonraceService::can_generate(service_monrace_id));
}

TEST_CASE("MonraceService::is_suitable_for_nightmare() requires an eldritch horror above the current level")
{
    test::MonraceListTestAccess monraces;
    auto &monrace = MonraceList::get_instance().emplace(service_monrace_id);
    const ScopedLevels levels(10, 10);
    CHECK_UNARY_FALSE(MonraceService::is_suitable_for_nightmare(service_monrace_id));

    monrace.misc_flags.set(MonsterMiscType::ELDRITCH_HORROR);
    monrace.level = 10;
    CHECK_UNARY_FALSE(MonraceService::is_suitable_for_nightmare(service_monrace_id));

    monrace.level = 11;
    CHECK_UNARY(MonraceService::is_suitable_for_nightmare(service_monrace_id));
}
