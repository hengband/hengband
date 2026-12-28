/*!
 * @file test-spells-death.cpp
 * @brief 暗黒領域の時限効果と呪文の威力の値のテスト
 */

#include "spell-realm/spells-death.h"
#include "util/dice.h"
#include <doctest/doctest.h>
#include <tl/optional.hpp>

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

TEST_CASE("DeathSpellPower dark bolt dice grows by one die every four levels")
{
    CHECK_EQ(DeathSpellPower::get_dark_bolt_dice(15), Dice(10, 8));
    CHECK_EQ(DeathSpellPower::get_dark_bolt_dice(16), Dice(10, 8));
    CHECK_EQ(DeathSpellPower::get_dark_bolt_dice(17), Dice(11, 8));
    CHECK_EQ(DeathSpellPower::get_dark_bolt_dice(30), Dice(14, 8));
    CHECK_EQ(DeathSpellPower::get_dark_bolt_dice(50), Dice(19, 8));
}

TEST_CASE("DeathSpellPower vampiric bolt damage is twice the level")
{
    CHECK_EQ(DeathSpellPower::get_vampiric_bolt_damage(21), 42);
    CHECK_EQ(DeathSpellPower::get_vampiric_bolt_damage(32), 64);
    CHECK_EQ(DeathSpellPower::get_vampiric_bolt_damage(50), 100);
}

TEST_CASE("DeathSpellPower nether wave dice has six sides per level")
{
    CHECK_EQ(DeathSpellPower::get_nether_wave_dice(36), Dice(1, 216));
    CHECK_EQ(DeathSpellPower::get_nether_wave_dice(45), Dice(1, 270));
    CHECK_EQ(DeathSpellPower::get_nether_wave_dice(50), Dice(1, 300));
}

TEST_CASE("DeathSpellPower nether wave heals lost HP times level over 666")
{
    CHECK_EQ(DeathSpellPower::calc_nether_wave_heal(0, 50), 0);
    CHECK_EQ(DeathSpellPower::calc_nether_wave_heal(13, 50), 0);
    CHECK_EQ(DeathSpellPower::calc_nether_wave_heal(14, 50), 1);
    CHECK_EQ(DeathSpellPower::calc_nether_wave_heal(666, 36), 36);
    CHECK_EQ(DeathSpellPower::calc_nether_wave_heal(666, 50), 50);
    CHECK_EQ(DeathSpellPower::calc_nether_wave_heal(1505, 50), 112);
    CHECK_EQ(DeathSpellPower::calc_nether_wave_heal(1505, 36), 81);
}

TEST_CASE("DeathSpellPower darkness storm uses the blue magic formula")
{
    CHECK_EQ(DeathSpellPower::get_darkness_storm_base(43), 394);
    CHECK_EQ(DeathSpellPower::get_darkness_storm_base(45), 410);
    CHECK_EQ(DeathSpellPower::get_darkness_storm_base(50), 450);
    CHECK_EQ(DeathSpellPower::get_darkness_storm_dice(), Dice(10, 10));
}

TEST_CASE("DeathSpellPower dark mist damage is ten plus half the level")
{
    CHECK_EQ(DeathSpellPower::get_dark_mist_damage(3), 11);
    CHECK_EQ(DeathSpellPower::get_dark_mist_damage(10), 15);
    CHECK_EQ(DeathSpellPower::get_dark_mist_damage(20), 20);
    CHECK_EQ(DeathSpellPower::get_dark_mist_damage(50), 35);
}

TEST_CASE("DeathSpellPower bone count adds one every ten levels")
{
    CHECK_EQ(DeathSpellPower::get_bone_count(1), 3);
    CHECK_EQ(DeathSpellPower::get_bone_count(9), 3);
    CHECK_EQ(DeathSpellPower::get_bone_count(10), 4);
    CHECK_EQ(DeathSpellPower::get_bone_count(30), 6);
    CHECK_EQ(DeathSpellPower::get_bone_count(49), 7);
    CHECK_EQ(DeathSpellPower::get_bone_count(50), 8);
}

TEST_CASE("DeathSpellPower dark grasp damage is five times the level")
{
    CHECK_EQ(DeathSpellPower::get_dark_grasp_damage(25), 125);
    CHECK_EQ(DeathSpellPower::get_dark_grasp_damage(35), 175);
    CHECK_EQ(DeathSpellPower::get_dark_grasp_damage(50), 250);
}

TEST_CASE("DeathSpellPower soul incineration uses the sunfall formula")
{
    CHECK_EQ(DeathSpellPower::get_soul_incineration_damage(40), 180);
    CHECK_EQ(DeathSpellPower::get_soul_incineration_damage(45), 190);
    CHECK_EQ(DeathSpellPower::get_soul_incineration_damage(50), 200);
}

TEST_CASE("DeathSpellPower death breath damage equals the current HP and is never negative")
{
    CHECK_EQ(DeathSpellPower::get_death_breath_damage(858), 858);
    CHECK_EQ(DeathSpellPower::get_death_breath_damage(1), 1);
    CHECK_EQ(DeathSpellPower::get_death_breath_damage(0), 0);
    CHECK_EQ(DeathSpellPower::get_death_breath_damage(-30), 0);
}

TEST_CASE("DeathSpellPower genocide power doubles at the mage aptitude or above")
{
    // 段階が負の職業と、段階の無い職業は、レベル + 50 のまま
    CHECK_EQ(DeathSpellPower::get_genocide_power(50, -1), 100);
    CHECK_EQ(DeathSpellPower::get_genocide_power(50, -3), 100);
    CHECK_EQ(DeathSpellPower::get_genocide_power(50, tl::nullopt), 100);
    CHECK_EQ(DeathSpellPower::get_genocide_power(24, -2), 74);

    // メイジの段階 (0) 以上の職業は 2 倍
    CHECK_EQ(DeathSpellPower::get_genocide_power(50, 0), 200);
    CHECK_EQ(DeathSpellPower::get_genocide_power(50, 1), 200);
    CHECK_EQ(DeathSpellPower::get_genocide_power(50, 2), 200);
    CHECK_EQ(DeathSpellPower::get_genocide_power(24, 0), 148);
    CHECK_EQ(DeathSpellPower::get_genocide_power(39, 2), 178);
}

TEST_CASE("DeathSpellExtraEffect adds effects at fixed levels")
{
    CHECK_UNARY_FALSE(DeathSpellExtraEffect::has_see_invisible(19));
    CHECK_UNARY(DeathSpellExtraEffect::has_see_invisible(20));

    CHECK_UNARY_FALSE(DeathSpellExtraEffect::has_horror_resistance(24));
    CHECK_UNARY(DeathSpellExtraEffect::has_horror_resistance(25));

    CHECK_UNARY_FALSE(DeathSpellExtraEffect::has_poison_resistance(24));
    CHECK_UNARY(DeathSpellExtraEffect::has_poison_resistance(25));

    CHECK_UNARY_FALSE(DeathSpellExtraEffect::has_nether_resistance(29));
    CHECK_UNARY(DeathSpellExtraEffect::has_nether_resistance(30));
    CHECK_UNARY(DeathSpellExtraEffect::has_nether_resistance(50));
}
