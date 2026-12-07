/*!
 * @brief 時限効果のセッターが、モンスター自身の残りターンを更新することのテスト
 */

#include "monster/monster-status-setter.h"
#include "monster/monster-timed-effects.h"
#include "system/deferred-update-requests.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "test/scoped-redrawing-flags.h"
#include "test/system/monrace-list-test-access.h"

#include <doctest/doctest.h>
#include <memory>
#include <vector>

namespace {

std::vector<short> collected_indices(const FloorType &floor, MonsterTimedEffect mte)
{
    const auto indices = floor.collect_monster_indices(mte);
    return { indices.begin(), indices.end() };
}

}

TEST_CASE("Monster timed effect setters store the duration on the monster")
{
    const auto restore_flags = test::scoped_restore_redrawing_flags<StatusRecalculatingFlag>();
    // 睡眠の変化は種族の光源フラグを見るので、空の定義を用意する
    test::MonraceListTestAccess monraces_guard;
    MonraceList::get_instance().emplace(MonraceId::FILTHY_URCHIN);
    auto floor_ptr = std::make_unique<FloorType>();
    auto &floor = *floor_ptr;
    floor.m_max = 2;
    floor.m_list[1].r_idx = MonraceId::FILTHY_URCHIN;
    const std::vector<short> index_one{ 1 };

    SUBCASE("Sleep is clamped and only a change is reported")
    {
        CHECK_UNARY(set_monster_csleep(floor, 1, 10001));
        CHECK_EQ(floor.m_list[1].get_remaining_sleep(), 10000);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::SLEEP), index_one);
        CHECK_UNARY_FALSE(set_monster_csleep(floor, 1, 20000));
        CHECK_EQ(floor.m_list[1].get_remaining_sleep(), 10000);
        CHECK_UNARY(set_monster_csleep(floor, 1, -4));
        CHECK_EQ(floor.m_list[1].get_remaining_sleep(), 0);
        CHECK_UNARY_FALSE(set_monster_csleep(floor, 1, -1));
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::SLEEP), std::vector<short>{});
    }

    SUBCASE("Acceleration is clamped to 200")
    {
        CHECK_UNARY(set_monster_fast(floor, 1, 201));
        CHECK_EQ(floor.m_list[1].get_remaining_acceleration(), 200);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::FAST), index_one);
        CHECK_UNARY_FALSE(set_monster_fast(floor, 1, 500));
        CHECK_UNARY(set_monster_fast(floor, 1, 0));
        CHECK_EQ(floor.m_list[1].get_remaining_acceleration(), 0);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::FAST), std::vector<short>{});
        CHECK_EQ(floor.m_list[1].get_remaining_sleep(), 0);
    }

    SUBCASE("Each setter changes only its own effect")
    {
        CHECK_UNARY(set_monster_csleep(floor, 1, 10));
        CHECK_UNARY(set_monster_fast(floor, 1, 11));
        CHECK_UNARY(set_monster_slow(floor, 1, 12));
        CHECK_UNARY(set_monster_stunned(floor, 1, 13));
        CHECK_UNARY(set_monster_confused(floor, 1, 14));
        CHECK_UNARY(set_monster_monfear(floor, 1, 15));
        CHECK_UNARY(set_monster_invulner(floor, 1, 16, false));

        const auto &monster = floor.m_list[1];
        CHECK_EQ(monster.get_remaining_sleep(), 10);
        CHECK_EQ(monster.get_remaining_acceleration(), 11);
        CHECK_EQ(monster.get_remaining_deceleration(), 12);
        CHECK_EQ(monster.get_remaining_stun(), 13);
        CHECK_EQ(monster.get_remaining_confusion(), 14);
        CHECK_EQ(monster.get_remaining_fear(), 15);
        CHECK_EQ(monster.get_remaining_invulnerability(), 16);
        CHECK_EQ(monster.energy_need, 0);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::SLEEP), index_one);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::FAST), index_one);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::SLOW), index_one);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::STUN), index_one);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::CONFUSION), index_one);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::FEAR), index_one);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::INVULNERABILITY), index_one);
    }

    SUBCASE("Clearing one effect leaves the others")
    {
        set_monster_csleep(floor, 1, 10);
        set_monster_fast(floor, 1, 11);
        set_monster_stunned(floor, 1, 13);
        CHECK_UNARY(set_monster_fast(floor, 1, 0));

        CHECK_EQ(floor.m_list[1].get_remaining_sleep(), 10);
        CHECK_EQ(floor.m_list[1].get_remaining_acceleration(), 0);
        CHECK_EQ(floor.m_list[1].get_remaining_stun(), 13);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::SLEEP), index_one);
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::FAST), std::vector<short>{});
        CHECK_EQ(collected_indices(floor, MonsterTimedEffect::STUN), index_one);
    }
}
