/*!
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

struct TimedEffectAccess {
    MonsterTimedEffect effect;
    short (MonsterEntity::*remaining)() const;
    bool (MonsterEntity::*active)() const;
};

const TimedEffectAccess TIMED_EFFECTS[] = {
    { MonsterTimedEffect::SLEEP, &MonsterEntity::get_remaining_sleep, &MonsterEntity::is_asleep },
    { MonsterTimedEffect::FAST, &MonsterEntity::get_remaining_acceleration, &MonsterEntity::is_accelerated },
    { MonsterTimedEffect::SLOW, &MonsterEntity::get_remaining_deceleration, &MonsterEntity::is_decelerated },
    { MonsterTimedEffect::STUN, &MonsterEntity::get_remaining_stun, &MonsterEntity::is_stunned },
    { MonsterTimedEffect::CONFUSION, &MonsterEntity::get_remaining_confusion, &MonsterEntity::is_confused },
    { MonsterTimedEffect::FEAR, &MonsterEntity::get_remaining_fear, &MonsterEntity::is_fearful },
    { MonsterTimedEffect::INVULNERABILITY, &MonsterEntity::get_remaining_invulnerability, &MonsterEntity::is_invulnerable },
};

void expect_all_zero(const MonsterEntity &monster)
{
    for (const auto &access : TIMED_EFFECTS) {
        CAPTURE(enum2i(access.effect));
        CHECK_EQ(monster.get_timed_effect(access.effect), 0);
        CHECK_EQ((monster.*access.remaining)(), 0);
        CHECK_UNARY_FALSE((monster.*access.active)());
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
        for (const auto &access : TIMED_EFFECTS) {
            CAPTURE(enum2i(access.effect));
            monster.set_timed_effect(access.effect, 0);
            CHECK_UNARY_FALSE((monster.*access.active)());

            monster.set_timed_effect(access.effect, 1);
            CHECK_EQ((monster.*access.remaining)(), 1);
            CHECK_EQ(monster.get_timed_effect(access.effect), 1);
            CHECK_UNARY((monster.*access.active)());

            // 負の残りターンは値として残り、効果中とは扱わない
            monster.set_timed_effect(access.effect, -1);
            CHECK_EQ((monster.*access.remaining)(), -1);
            CHECK_UNARY_FALSE((monster.*access.active)());

            monster.set_timed_effect(access.effect, 0);
        }

        expect_all_zero(monster);
    }

    SUBCASE("Setting one effect leaves the other effects unchanged")
    {
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 12);
        monster.set_timed_effect(MonsterTimedEffect::CONFUSION, 4);
        CHECK_EQ(monster.get_remaining_sleep(), 12);
        CHECK_EQ(monster.get_remaining_confusion(), 4);
        CHECK_EQ(monster.get_remaining_acceleration(), 0);
        CHECK_EQ(monster.get_remaining_deceleration(), 0);
        CHECK_EQ(monster.get_remaining_stun(), 0);
        CHECK_EQ(monster.get_remaining_fear(), 0);
        CHECK_EQ(monster.get_remaining_invulnerability(), 0);
    }

    SUBCASE("An unknown effect is rejected and the stored values stay")
    {
        monster.set_timed_effect(MonsterTimedEffect::STUN, 8);
        CHECK_THROWS_AS(monster.get_timed_effect(MonsterTimedEffect::MAX), std::out_of_range);
        CHECK_THROWS_AS(monster.set_timed_effect(MonsterTimedEffect::MAX, 1), std::out_of_range);
        CHECK_EQ(monster.get_remaining_stun(), 8);
        CHECK_EQ(monster.get_remaining_sleep(), 0);
        monster.set_timed_effect(MonsterTimedEffect::FEAR, 2);
        CHECK_EQ(monster.get_remaining_fear(), 2);
    }

    SUBCASE("wipe resets every effect and keeps the kinds")
    {
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 9);
        monster.set_timed_effect(MonsterTimedEffect::FAST, -3);
        monster.wipe();
        expect_all_zero(monster);
        monster.set_timed_effect(MonsterTimedEffect::SLOW, 5);
        CHECK_EQ(monster.get_remaining_deceleration(), 5);
    }

    SUBCASE("clone copies the effects without sharing later changes")
    {
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 15);
        monster.set_timed_effect(MonsterTimedEffect::INVULNERABILITY, 6);
        auto cloned = monster.clone();
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 1);
        cloned.set_timed_effect(MonsterTimedEffect::INVULNERABILITY, 2);
        CHECK_EQ(monster.get_remaining_sleep(), 1);
        CHECK_EQ(monster.get_remaining_invulnerability(), 6);
        CHECK_EQ(cloned.get_remaining_sleep(), 15);
        CHECK_EQ(cloned.get_remaining_invulnerability(), 2);
        CHECK_EQ(cloned.get_remaining_acceleration(), 0);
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
        CHECK_EQ(destination.get_remaining_sleep(), 7);
        CHECK_EQ(destination.get_remaining_fear(), 4);
        CHECK_EQ(destination.get_remaining_stun(), 0);
        expect_all_zero(monster);
        CHECK_UNARY_FALSE(monster.is_valid());
        monster.set_timed_effect(MonsterTimedEffect::FAST, 1);
        CHECK_EQ(monster.get_remaining_acceleration(), 1);
    }
}
