/*!
 * @file test-player-status-flags.cpp
 * @brief プレイヤーの能力のフラグの判定のテスト
 *
 * player/player-status-flags.h の発光 (has_lite()) が、忍者ではマンチキンの性格と吸血鬼 (種族・変身) の分だけを除くことを確かめる。
 * 暗視を持つ理由 (SeeNocto::collect_causes()) が、忍者の職業と時限の暗視から決まることを確かめる。
 */

#include "inventory/inventory-slot-types.h"
#include "mutation/mutation-flag-types.h"
#include "object-enchant/tr-types.h"
#include "player-info/class-types.h"
#include "player-info/race-info.h"
#include "player-info/race-types.h"
#include "player/player-personality-types.h"
#include "player/player-status-flags.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "test/scoped-vector-wrapper.h"
#include <doctest/doctest.h>
#include <memory>

TEST_CASE("has_lite excludes only the munchkin and vampire light for ninjas")
{
    test::ScopedVectorWrapper<BaseitemList> saved_items{ BaseitemList::get_instance() };
    BaseitemList::get_instance().resize(2);
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    player_ptr->lev = 1;

    SUBCASE("munchkin")
    {
        player_ptr->ppersonality = PERSONALITY_MUNCHKIN;
        player_ptr->pclass = PlayerClassType::WARRIOR;
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_PERSONALITY);
        player_ptr->pclass = PlayerClassType::NINJA;
        CHECK_EQ(has_lite(player_ptr), 0);
        // 除くのはこの理由の発光だけで、ほかの理由の発光は残る
        player_ptr->ult_res = 1;
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_MAGIC_TIME_EFFECT);
    }

    SUBCASE("vampire race")
    {
        player_ptr->prace = PlayerRaceType::VAMPIRE;
        player_ptr->pclass = PlayerClassType::WARRIOR;
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_RACE);
        player_ptr->pclass = PlayerClassType::NINJA;
        CHECK_EQ(has_lite(player_ptr), 0);
        // 除くのはこの理由の発光だけで、ほかの理由の発光は残る
        player_ptr->ult_res = 1;
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_MAGIC_TIME_EFFECT);
    }

    SUBCASE("vampire form")
    {
        player_ptr->mimic_form = MimicKindType::VAMPIRE;
        player_ptr->pclass = PlayerClassType::WARRIOR;
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_RACE);
        player_ptr->pclass = PlayerClassType::NINJA;
        CHECK_EQ(has_lite(player_ptr), 0);
        // 除くのはこの理由の発光だけで、ほかの理由の発光は残る
        player_ptr->ult_res = 1;
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_MAGIC_TIME_EFFECT);
    }

    SUBCASE("fire body mutation")
    {
        player_ptr->pclass = PlayerClassType::NINJA;
        player_ptr->muta.set(PlayerMutationType::FIRE_BODY);
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_MUTATION);
    }

    SUBCASE("temporary fire aura")
    {
        player_ptr->pclass = PlayerClassType::NINJA;
        player_ptr->tim_sh_fire = 1;
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_MAGIC_TIME_EFFECT);
    }

    SUBCASE("fire aura of equipment")
    {
        player_ptr->pclass = PlayerClassType::NINJA;
        auto &helm = *player_ptr->inventory[INVEN_HEAD];
        helm.bi_id = 1;
        helm.art_flags.set(TR_SH_FIRE);
        CHECK_EQ(has_lite(player_ptr), FLAG_CAUSE_INVEN_HEAD);
    }
}

TEST_CASE("SeeNocto::collect_causes follows the ninja class and the timed night sight")
{
    CHECK_EQ(SeeNocto::collect_causes(PlayerClassType::WARRIOR, false), FLAG_CAUSE_NONE);
    CHECK_EQ(SeeNocto::collect_causes(PlayerClassType::WARRIOR, true), FLAG_CAUSE_MAGIC_TIME_EFFECT);
    CHECK_EQ(SeeNocto::collect_causes(PlayerClassType::NINJA, true), FLAG_CAUSE_CLASS | FLAG_CAUSE_MAGIC_TIME_EFFECT);
    CHECK_EQ(SeeNocto::collect_causes(PlayerClassType::NINJA, false), FLAG_CAUSE_CLASS);
}
