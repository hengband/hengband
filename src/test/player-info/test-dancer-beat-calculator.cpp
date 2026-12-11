/*!
 * @file test-dancer-beat-calculator.cpp
 * @date 2026/12/11
 * @author Habu
 * @brief 踊り子の拍の計算のテスト
 */

#include "player-info/dancer-beat-calculator.h"
#include <doctest/doctest.h>

TEST_CASE("Dancer stage cap depends on the floor around the dancer")
{
    // 幅 1 の通路 (床 4)・部屋の隅 (床 8)・壁ぎわ (床 14)・部屋の中央 (床 24)
    CHECK(dancer_beat::calc_stage_cap(4, false) == 2);
    CHECK(dancer_beat::calc_stage_cap(8, false) == 4);
    CHECK(dancer_beat::calc_stage_cap(14, false) == 7);
    CHECK(dancer_beat::calc_stage_cap(24, false) == dancer_beat::MAX_BEAT);
    CHECK(dancer_beat::calc_stage_cap(0, false) == 0);

    SUBCASE("Heavy armor halves the cap")
    {
        CHECK(dancer_beat::calc_stage_cap(24, true) == dancer_beat::MAX_BEAT / 2);
        CHECK(dancer_beat::calc_stage_cap(4, true) == 1);
    }
}

TEST_CASE("Dancer gains more beat by stepping in a new direction")
{
    const Pos2DVec none(0, 0);
    const Pos2DVec east(0, 1);
    const Pos2DVec west(0, -1);
    const Pos2DVec north(-1, 0);
    const Pos2DVec north_east(-1, 1);

    // 直前に動いていなければステップにならない
    CHECK(dancer_beat::calc_move_gain(none, east) == 1);

    // 同じ向きに進み続けてもステップにならない
    CHECK(dancer_beat::calc_move_gain(east, east) == 1);

    // 直前にいたマスへ戻る往復はステップにならない
    CHECK(dancer_beat::calc_move_gain(east, west) == 1);

    // 向きを変えるとステップになる
    CHECK(dancer_beat::calc_move_gain(east, north) == 2);
    CHECK(dancer_beat::calc_move_gain(east, north_east) == 2);
}

TEST_CASE("Dancer evasion grows with the audience")
{
    CHECK(dancer_beat::calc_audience_bonus_percent(0) == 0);
    CHECK(dancer_beat::calc_audience_bonus_percent(1) == 10);
    CHECK(dancer_beat::calc_audience_bonus_percent(10) == 100);
    CHECK(dancer_beat::calc_audience_bonus_percent(30) == dancer_beat::MAX_AUDIENCE_BONUS_PERCENT);

    // 拍が 0 なら観客がいくら多くても上がらない
    CHECK(dancer_beat::calc_ac_bonus(0, 10, 50) == 0);

    // Lv50・拍 10 で 60、観客 10 体で 2 倍になる
    CHECK(dancer_beat::calc_ac_bonus(10, 0, 50) == 60);
    CHECK(dancer_beat::calc_ac_bonus(10, 10, 50) == 120);
    CHECK(dancer_beat::calc_ac_bonus(10, 1, 50) == 66);
}

TEST_CASE("Dancer sees through area attacks with beat")
{
    CHECK(dancer_beat::calc_evaded_damage(0, 100) == 100);
    CHECK(dancer_beat::calc_evaded_damage(5, 100) == 80);
    CHECK(dancer_beat::calc_evaded_damage(10, 100) == 60);
    CHECK(dancer_beat::calc_evaded_damage(10, 0) == 0);
}

TEST_CASE("Dancer afterimage fools weak monsters more often")
{
    CHECK(dancer_beat::calc_afterimage_chance(0, 0, false) == 0);
    CHECK(dancer_beat::calc_afterimage_chance(10, 0, false) == 50);
    CHECK(dancer_beat::calc_afterimage_chance(10, 30, false) == 40);
    CHECK(dancer_beat::calc_afterimage_chance(10, 30, true) == 10);
    CHECK(dancer_beat::calc_afterimage_chance(2, 60, false) == 0);
}

TEST_CASE("Dancer shines brighter with beat")
{
    CHECK(dancer_beat::calc_light_bonus(0) == 0);
    CHECK(dancer_beat::calc_light_bonus(4) == 0);
    CHECK(dancer_beat::calc_light_bonus(5) == 1);
    CHECK(dancer_beat::calc_light_bonus(9) == 1);
    CHECK(dancer_beat::calc_light_bonus(10) == 2);
}

TEST_CASE("Dancer footwork blows grow with level but stay below normal blows")
{
    // レベル 15 ごとに 1 回増える
    CHECK(dancer_beat::calc_footwork_blows(1, 6) == 1);
    CHECK(dancer_beat::calc_footwork_blows(15, 6) == 2);
    CHECK(dancer_beat::calc_footwork_blows(30, 6) == 3);
    CHECK(dancer_beat::calc_footwork_blows(45, 6) == 4);

    SUBCASE("Footwork blows stay below normal blows, but at least one")
    {
        CHECK(dancer_beat::calc_footwork_blows(45, 4) == 3);
        CHECK(dancer_beat::calc_footwork_blows(30, 2) == 1);
        CHECK(dancer_beat::calc_footwork_blows(30, 1) == 1);
    }
}

TEST_CASE("Dancer dances grow stronger with beat")
{
    // 誘いの舞はレベルの高いモンスターとユニークに効きにくい
    CHECK(dancer_beat::calc_lure_chance(0, 0, false) == 0);
    CHECK(dancer_beat::calc_lure_chance(10, 0, false) == 60);
    CHECK(dancer_beat::calc_lure_chance(10, 40, false) == 40);
    CHECK(dancer_beat::calc_lure_chance(10, 40, true) == 20);
    CHECK(dancer_beat::calc_lure_chance(1, 40, false) == 0);

    CHECK(dancer_beat::calc_bewilder_power(0, 20) == 20);
    CHECK(dancer_beat::calc_bewilder_power(10, 20) == 70);

    CHECK(dancer_beat::calc_discern_range(0) == 0);
    CHECK(dancer_beat::calc_discern_range(10) == 20);

    // 鼓舞の舞は拍 2 につき +1、最大 +5
    CHECK(dancer_beat::calc_inspire_speed(0) == 0);
    CHECK(dancer_beat::calc_inspire_speed(1) == 0);
    CHECK(dancer_beat::calc_inspire_speed(5) == 2);
    CHECK(dancer_beat::calc_inspire_speed(10) == dancer_beat::MAX_INSPIRE_SPEED);
}

TEST_CASE("Dancer finishing moves scale with the beat used")
{
    CHECK(dancer_beat::calc_fan_slash_damage(0, 20) == 0);
    CHECK(dancer_beat::calc_fan_slash_damage(10, 20) == 100);
    CHECK(dancer_beat::calc_fan_slash_damage(3, 5) == 15);

    CHECK(dancer_beat::calc_survey_range(1) == 3);
    CHECK(dancer_beat::calc_survey_range(10) == 30);

    CHECK(dancer_beat::calc_leap_distance(4) == 4);
    CHECK(dancer_beat::calc_leap_distance(15) == dancer_beat::MAX_BEAT);

    CHECK(dancer_beat::calc_shadow_step_blows(1) == 1);
    CHECK(dancer_beat::calc_shadow_step_blows(5) == 2);
    CHECK(dancer_beat::calc_shadow_step_blows(10) == 5);
    CHECK(dancer_beat::calc_shadow_step_blows(15) == 5);
}

TEST_CASE("Dancer dazzle raises the afterimage chance and deflects bolts")
{
    CHECK(dancer_beat::calc_dazzled_afterimage_chance(0) == 0);
    CHECK(dancer_beat::calc_dazzled_afterimage_chance(40) == 60);
    CHECK(dancer_beat::calc_dazzled_afterimage_chance(80) == 100);

    CHECK(dancer_beat::calc_deflect_chance(0, 0, false) == 0);
    CHECK(dancer_beat::calc_deflect_chance(10, 0, false) == 40);
    CHECK(dancer_beat::calc_deflect_chance(10, 40, false) == 30);
    CHECK(dancer_beat::calc_deflect_chance(10, 40, true) == 15);
    CHECK(dancer_beat::calc_deflect_chance(1, 40, false) == 0);
}

TEST_CASE("Dancer late finishing moves scale with the beat used")
{
    CHECK(dancer_beat::calc_applause_stun_power(0, 30) == 30);
    CHECK(dancer_beat::calc_applause_stun_power(10, 30) == 80);
    CHECK(dancer_beat::calc_applause_heal(10, 5) == 150);
    CHECK(dancer_beat::calc_applause_heal(10, 0) == 0);

    CHECK(dancer_beat::calc_charm_chance(10, 30, 50) == 60);
    CHECK(dancer_beat::calc_charm_chance(1, 30, 80) == 0);
    CHECK(dancer_beat::calc_charm_chance(10, 50, 0) == dancer_beat::MAX_CHARM_PERCENT);

    CHECK(dancer_beat::calc_rose_toss_damage(10, 30) == 200);
    CHECK(dancer_beat::calc_rose_toss_damage(15, 30) == 200);
    CHECK(dancer_beat::calc_rose_toss_damage(1, 28) == 19);

    CHECK(dancer_beat::calc_finale_damage(10, 45) == 450);
    CHECK(dancer_beat::calc_finale_damage(15, 45) == 450);
}
