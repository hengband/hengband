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
