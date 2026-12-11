/*!
 * @file test-monster-entity.cpp
 * @date 2026/12/09
 * @author Hourier
 * @brief モンスターの時限効果は種類が固定で、値だけが変わることのテスト
 */

#include "monster/monster-timed-effects.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/monster-entity.h"
#include "util/enum-converter.h"

#include <doctest/doctest.h>
#include <stdexcept>
#include <utility>

namespace {

void expect_all_zero(const MonsterEntity &monster)
{
    for (const auto effect : MONSTER_TIMED_EFFECT_RANGE) {
        CAPTURE(enum2i(effect));
        CHECK_EQ(monster.get_timed_effect(effect), 0);
        CHECK_UNARY_FALSE(monster.has_timed_effect(effect));
    }
}

}

TEST_CASE("Monster timed effects keep a fixed set of kinds")
{
    MonsterEntity monster;

    SUBCASE("A new monster has every effect at zero")
    {
        expect_all_zero(monster);
    }

    SUBCASE("Only a positive duration makes the effect active")
    {
        for (const auto effect : MONSTER_TIMED_EFFECT_RANGE) {
            CAPTURE(enum2i(effect));
            monster.set_timed_effect(effect, 0);
            CHECK_UNARY_FALSE(monster.has_timed_effect(effect));

            monster.set_timed_effect(effect, 1);
            CHECK_EQ(monster.get_timed_effect(effect), 1);
            CHECK_UNARY(monster.has_timed_effect(effect));

            // 負の残りターンは値として残り、効果中とは扱わない
            monster.set_timed_effect(effect, -1);
            CHECK_EQ(monster.get_timed_effect(effect), -1);
            CHECK_UNARY_FALSE(monster.has_timed_effect(effect));

            monster.set_timed_effect(effect, 0);
        }

        expect_all_zero(monster);
    }

    SUBCASE("Setting one effect leaves the other effects unchanged")
    {
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 12);
        monster.set_timed_effect(MonsterTimedEffect::CONFUSION, 4);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLEEP), 12);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::CONFUSION), 4);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::FAST), 0);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLOW), 0);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::STUN), 0);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::FEAR), 0);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::INVULNERABILITY), 0);
    }

    SUBCASE("An unknown effect is rejected and the stored values stay")
    {
        monster.set_timed_effect(MonsterTimedEffect::STUN, 8);
        CHECK_THROWS_AS(monster.get_timed_effect(MonsterTimedEffect::MAX), std::out_of_range);
        CHECK_THROWS_AS(monster.set_timed_effect(MonsterTimedEffect::MAX, 1), std::out_of_range);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::STUN), 8);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLEEP), 0);
        monster.set_timed_effect(MonsterTimedEffect::FEAR, 2);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::FEAR), 2);
    }

    SUBCASE("wipe resets every effect and keeps the kinds")
    {
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 9);
        monster.set_timed_effect(MonsterTimedEffect::FAST, -3);
        monster.wipe();
        expect_all_zero(monster);
        monster.set_timed_effect(MonsterTimedEffect::SLOW, 5);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLOW), 5);
    }

    SUBCASE("clone copies the effects without sharing later changes")
    {
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 15);
        monster.set_timed_effect(MonsterTimedEffect::INVULNERABILITY, 6);
        auto cloned = monster.clone();
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 1);
        cloned.set_timed_effect(MonsterTimedEffect::INVULNERABILITY, 2);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLEEP), 1);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::INVULNERABILITY), 6);
        CHECK_EQ(cloned.get_timed_effect(MonsterTimedEffect::SLEEP), 15);
        CHECK_EQ(cloned.get_timed_effect(MonsterTimedEffect::INVULNERABILITY), 2);
        CHECK_EQ(cloned.get_timed_effect(MonsterTimedEffect::FAST), 0);
    }

    SUBCASE("Moving a monster takes its effects and leaves a zeroed monster")
    {
        monster.r_idx = MonraceId::FILTHY_URCHIN;
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 7);
        monster.set_timed_effect(MonsterTimedEffect::FEAR, 4);
        MonsterEntity destination;
        destination.set_timed_effect(MonsterTimedEffect::STUN, 9);
        destination = std::exchange(monster, {});
        CHECK_EQ(destination.r_idx, MonraceId::FILTHY_URCHIN);
        CHECK_UNARY(destination.is_valid());
        CHECK_EQ(destination.get_timed_effect(MonsterTimedEffect::SLEEP), 7);
        CHECK_EQ(destination.get_timed_effect(MonsterTimedEffect::FEAR), 4);
        CHECK_EQ(destination.get_timed_effect(MonsterTimedEffect::STUN), 0);
        expect_all_zero(monster);
        CHECK_UNARY_FALSE(monster.is_valid());
        monster.set_timed_effect(MonsterTimedEffect::FAST, 1);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::FAST), 1);
    }
}
