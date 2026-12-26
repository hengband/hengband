/*!
 * @file test-wizard-monster-timed-effect.cpp
 * @brief デバッグの時限効果付与のテスト
 */

#include "monster/monster-timed-effects.h"
#include "system/deferred-update-requests.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "test/scoped-redrawing-flags.h"
#include "test/system/monrace-list-test-access.h"
#include "wizard/wizard-monster-timed-effect.h"

#include <array>
#include <doctest/doctest.h>
#include <memory>
#include <string>

TEST_CASE("MonsterTimedEffectGrant stores the clamped duration without changing hit points")
{
    const auto restore_flags = test::scoped_restore_redrawing_flags<StatusRecalculatingFlag>();
    test::MonraceListTestAccess monraces_guard;
    MonraceList::get_instance().emplace(MonraceId::FILTHY_URCHIN);
    auto floor_ptr = std::make_unique<FloorType>();
    auto &floor = *floor_ptr;
    floor.m_max = 2;
    auto &monster = floor.m_list[1];
    monster.r_idx = MonraceId::FILTHY_URCHIN;
    monster.hp = 30;
    monster.maxhp = 30;

    SUBCASE("Each effect keeps the requested duration and hit points")
    {
        constexpr auto effects = std::to_array({
            MonsterTimedEffect::SLEEP,
            MonsterTimedEffect::FAST,
            MonsterTimedEffect::SLOW,
            MonsterTimedEffect::STUN,
            MonsterTimedEffect::CONFUSION,
            MonsterTimedEffect::FEAR,
            MonsterTimedEffect::INVULNERABILITY,
        });
        for (const auto effect : effects) {
            CAPTURE(effect);
            CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, effect, 50), 50);
            CHECK_EQ(monster.get_timed_effect(effect), 50);
            CHECK_EQ(monster.hp, 30);
            CHECK_EQ(monster.maxhp, 30);
        }
    }

    SUBCASE("Durations above the maximum are clamped")
    {
        CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, MonsterTimedEffect::FAST, 500), 200);
        CHECK_EQ(monster.hp, 30);

        CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, MonsterTimedEffect::SLEEP, 20000), 10000);
        CHECK_EQ(monster.hp, 30);
    }

    SUBCASE("Clearing haste leaves slow in place")
    {
        CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, MonsterTimedEffect::FAST, 11), 11);
        CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, MonsterTimedEffect::SLOW, 12), 12);
        CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, MonsterTimedEffect::FAST, 0), 0);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLOW), 12);
        CHECK_EQ(monster.hp, 30);
    }

    SUBCASE("Clearing invulnerability does not spend energy")
    {
        CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, MonsterTimedEffect::INVULNERABILITY, 16), 16);
        CHECK_EQ(MonsterTimedEffectGrant::apply(floor, 1, MonsterTimedEffect::INVULNERABILITY, 0), 0);
        CHECK_EQ(monster.energy_need, 0);
        CHECK_EQ(monster.hp, 30);
    }
}

TEST_CASE("The timed-effect message names the effect and the stored turns")
{
    const auto message = MonsterTimedEffectMessage::format("urchin", MonsterTimedEffect::FAST, 200);
    CHECK_NE(message.find(effect_type_to_label.at(MonsterTimedEffect::FAST)), std::string::npos);
    CHECK_NE(message.find("200"), std::string::npos);
}
