/*!
 * @file test-monster-status-setter.cpp
 * @brief ペット化と敵対化のテスト
 */

#include "avatar/avatar.h"
#include "monster-race/race-kind-flags.h"
#include "monster/monster-flag-types.h"
#include "monster/monster-status-setter.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "test/scoped-redrawing-flags.h"
#include "test/system/monrace-list-test-access.h"
#include "util/finalizer.h"
#include "view/display-messages.h"
#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>

TEST_CASE("set_pet marks the monster as a pet without completing a quest")
{
    test::MonraceListTestAccess monraces;
    auto &monrace = MonraceList::get_instance().emplace(MonraceId::FILTHY_URCHIN);
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    auto floor_unique = std::make_unique<FloorType>();
    auto *const floor_ptr = floor_unique.get();
    player_ptr->current_floor_ptr = floor_ptr;
    // 受託中クエストの階層と重ならないようにし、達成処理へ進まない
    floor_ptr->dun_level = 999999;
    auto &monster = floor_ptr->m_list[1];
    monster.r_idx = MonraceId::FILTHY_URCHIN;
    monster.sub_align = static_cast<decltype(monster.sub_align)>(SUB_ALIGN_EVIL);

    SUBCASE("A race without good or evil becomes neutral")
    {
        set_pet(player_ptr, monster);
        CHECK_UNARY(monster.is_pet());
        CHECK_EQ(monster.sub_align, SUB_ALIGN_NEUTRAL);
    }

    SUBCASE("A good or evil race keeps its sub-alignment")
    {
        monrace.kind_flags.set(MonsterKindType::GOOD);
        set_pet(player_ptr, monster);
        CHECK_UNARY(monster.is_pet());
        CHECK_EQ(monster.sub_align, SUB_ALIGN_EVIL);
    }
}

TEST_CASE("anger_monster turns only a friendly monster hostile")
{
    test::MonraceListTestAccess monraces;
    MonraceList::get_instance().emplace(MonraceId::FILTHY_URCHIN);
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    player_ptr->vir_types[0] = Virtue::INDIVIDUALISM;
    player_ptr->vir_types[1] = Virtue::HONOUR;
    player_ptr->vir_types[2] = Virtue::JUSTICE;
    player_ptr->vir_types[3] = Virtue::COMPASSION;
    auto monster_ptr = std::make_unique<MonsterEntity>();
    auto &monster = *monster_ptr;
    monster.r_idx = MonraceId::FILTHY_URCHIN;
    monster.ap_r_idx = MonraceId::FILTHY_URCHIN;
    auto &system = AngbandSystem::get_instance();
    const auto restore_phase_out = util::make_finalizer([&system, was_phase_out = system.is_phase_out()] {
        system.set_phase_out(was_phase_out);
    });

    SUBCASE("A monster that is not friendly is left unchanged")
    {
        ScopedMessageCapture capture;
        anger_monster(player_ptr, monster);
        CHECK_UNARY(capture.messages().empty());
        CHECK_UNARY_FALSE(monster.is_friendly());
        CHECK_EQ(player_ptr->virtues[0], 0);
    }

    SUBCASE("Phase out leaves a friendly monster friendly")
    {
        monster.mflag2.set(MonsterConstantFlagType::FRIENDLY);
        system.set_phase_out(true);
        ScopedMessageCapture capture;
        anger_monster(player_ptr, monster);
        CHECK_UNARY(capture.messages().empty());
        CHECK_UNARY(monster.is_friendly());
        CHECK_EQ(player_ptr->virtues[0], 0);
    }

    SUBCASE("A friendly monster becomes hostile and the virtues change")
    {
        const auto restore_srf = test::scoped_restore_redrawing_flags<StatusRecalculatingFlag>();
        system.set_phase_out(false);
        monster.mflag2.set(MonsterConstantFlagType::FRIENDLY);
        ScopedMessageCapture capture;
        anger_monster(player_ptr, monster);
#ifdef JP
        const auto message = "\xe4\xbd\x95\xe3\x81\x8b\xe3\x81\xaf\xe6\x80\x92\xe3\x81\xa3\xe3\x81\x9f\xef\xbc\x81"; //!< 何かは怒った！
#else
        const auto message = "It gets angry!";
#endif
        CHECK_EQ(capture.messages(), std::vector<std::string>{ message });
        CHECK_UNARY_FALSE(monster.is_friendly());
        CHECK_UNARY(monster.is_hostile());
        CHECK_EQ(player_ptr->virtues[0], 1);
        CHECK_EQ(player_ptr->virtues[1], -1);
        CHECK_EQ(player_ptr->virtues[2], -1);
        CHECK_EQ(player_ptr->virtues[3], -1);
    }
}
