/*!
 * @file test-monrace-service.cpp
 * @brief 種族定義とプレイ中の記録を組み合わせる処理のテスト
 *
 * 落とし物の最大と上質な品を覚えること、打撃を見た回数で威力を知ることを検証する。
 */

#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-service.h"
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
