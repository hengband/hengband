/*!
 * @file test-spells-death.cpp
 * @brief 暗黒領域の時限効果の値のテスト
 */

#include "spell-realm/spells-death.h"
#include "util/dice.h"
#include <doctest/doctest.h>

TEST_CASE("DeathRealmEffect::get_dark_aura_dice adds a die every ten levels")
{
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(1), Dice(2, 6));
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(9), Dice(2, 6));
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(10), Dice(3, 6));
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(20), Dice(4, 6));
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(29), Dice(4, 6));
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(30), Dice(5, 6));
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(40), Dice(6, 6));
    CHECK_EQ(DeathRealmEffect::get_dark_aura_dice(50), Dice(7, 6));
}

TEST_CASE("DeathRealmEffect::get_reaper_hand_multiplier rises at level 45")
{
    CHECK_EQ(DeathRealmEffect::get_reaper_hand_multiplier(1), 15);
    CHECK_EQ(DeathRealmEffect::get_reaper_hand_multiplier(30), 15);
    CHECK_EQ(DeathRealmEffect::get_reaper_hand_multiplier(44), 15);
    CHECK_EQ(DeathRealmEffect::get_reaper_hand_multiplier(45), 20);
    CHECK_EQ(DeathRealmEffect::get_reaper_hand_multiplier(50), 20);
}
