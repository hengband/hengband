/*!
 * @brief 時限効果のターン経過が、モンスター自身の残りターンを減らすことのテスト
 */

#include "monster/monster-status.h"
#include "monster/monster-timed-effects.h"
#include "system/deferred-update-requests.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "test/scoped-redrawing-flags.h"

#include <doctest/doctest.h>
#include <memory>

TEST_CASE("process_monsters_mtimed reduces the effect stored on each monster")
{
    const auto restore_flags = test::scoped_restore_redrawing_flags<StatusRecalculatingFlag>();
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    auto floor_unique = std::make_unique<FloorType>();
    auto *const floor_ptr = floor_unique.get();
    player_ptr->current_floor_ptr = floor_ptr;
    floor_ptr->m_max = 5;
    for (short i = 0; i <= 5; i++) {
        floor_ptr->m_list[i].r_idx = MonraceId::FILTHY_URCHIN;
    }

    // 0番、無効な種族、m_max 以上は処理しない。残りが 2 以上なら、切れたときのメッセージや視界判定には入らない
    floor_ptr->m_list[3].r_idx = MonraceId::PLAYER;
    floor_ptr->m_list[0].set_timed_effect(MonsterTimedEffect::FAST, 8);
    floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::FAST, 5);
    floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 20);
    floor_ptr->m_list[2].set_timed_effect(MonsterTimedEffect::FAST, 3);
    floor_ptr->m_list[3].set_timed_effect(MonsterTimedEffect::FAST, 8);
    floor_ptr->m_list[4].set_timed_effect(MonsterTimedEffect::FAST, 6);
    floor_ptr->m_list[5].set_timed_effect(MonsterTimedEffect::FAST, 6);

    process_monsters_mtimed(player_ptr, MonsterTimedEffect::FAST);

    CHECK_EQ(floor_ptr->m_list[0].get_timed_effect(MonsterTimedEffect::FAST), 8);
    CHECK_EQ(floor_ptr->m_list[1].get_timed_effect(MonsterTimedEffect::FAST), 4);
    CHECK_EQ(floor_ptr->m_list[1].get_timed_effect(MonsterTimedEffect::SLEEP), 20);
    CHECK_EQ(floor_ptr->m_list[2].get_timed_effect(MonsterTimedEffect::FAST), 2);
    CHECK_EQ(floor_ptr->m_list[3].get_timed_effect(MonsterTimedEffect::FAST), 8);
    CHECK_EQ(floor_ptr->m_list[4].get_timed_effect(MonsterTimedEffect::FAST), 5);
    CHECK_EQ(floor_ptr->m_list[5].get_timed_effect(MonsterTimedEffect::FAST), 6);
}
