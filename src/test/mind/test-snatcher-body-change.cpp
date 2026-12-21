/*!
 * @file test-snatcher-body-change.cpp
 * @date 2026/12/20
 * @brief 憑依術師の憑依 (mind/snatcher-body-change.cpp) の成否判定のテスト
 *
 * 憑依の成否判定が、乱数の値を引数に取る純粋な関数として、仕様どおりに計算されることを確かめる。
 */

#include "mind/snatcher-body-change.h"
#include <doctest/doctest.h>

// 自分の力はレベル x 2 で、恐怖・混乱している相手には、それぞれ +レベル
TEST_CASE("SnatcherBodyChange::calc_power: level x 2, plus level each for a fearful or confused target")
{
    CHECK_EQ(SnatcherBodyChange::calc_power(30, false, false), 60);
    CHECK_EQ(SnatcherBodyChange::calc_power(30, true, false), 90);
    CHECK_EQ(SnatcherBodyChange::calc_power(30, false, true), 90);
    CHECK_EQ(SnatcherBodyChange::calc_power(30, true, true), 120);
    CHECK_EQ(SnatcherBodyChange::calc_power(1, false, false), 2);
    CHECK_EQ(SnatcherBodyChange::calc_power(50, true, true), 200);
}

// 抵抗は (レベル + 1) x 5 x 現在HP / (2 x 最大HP) で、ユニークとクエスト対象は4倍
TEST_CASE("SnatcherBodyChange::calc_resistance: (level + 1) x 5 x current HP / (2 x max HP), x4 for uniques and quest targets")
{
    // 最大HPの1/5まで弱らせた、レベル59の相手
    CHECK_EQ(SnatcherBodyChange::calc_resistance(59, 20, 100, false), 30);
    CHECK_EQ(SnatcherBodyChange::calc_resistance(59, 20, 100, true), 120);

    // HPが満タンなら、抵抗は最大になる
    CHECK_EQ(SnatcherBodyChange::calc_resistance(59, 100, 100, false), 150);

    // HPが減るほど、抵抗は下がる
    CHECK_EQ(SnatcherBodyChange::calc_resistance(59, 0, 100, false), 0);
    CHECK_LT(SnatcherBodyChange::calc_resistance(59, 5, 100, false), SnatcherBodyChange::calc_resistance(59, 20, 100, false));

    // 整数の除算で切り捨てる
    CHECK_EQ(SnatcherBodyChange::calc_resistance(0, 100, 100, false), 2);

    // 最大HPが0以下でも、ゼロ除算にならない
    CHECK_EQ(SnatcherBodyChange::calc_resistance(59, 20, 0, false), 0);
    CHECK_EQ(SnatcherBodyChange::calc_resistance(59, 20, -1, true), 0);
}

// 乱数の値が抵抗以上なら成功する
TEST_CASE("SnatcherBodyChange::is_successful: succeeds when the roll reaches the resistance")
{
    constexpr auto power = 60;

    // 抵抗が30のとき、出目29は失敗、30以上は成功
    CHECK_UNARY_FALSE(SnatcherBodyChange::is_successful(power, 30, 29));
    CHECK_UNARY(SnatcherBodyChange::is_successful(power, 30, 30));
    CHECK_UNARY(SnatcherBodyChange::is_successful(power, 30, 60));

    // 抵抗が0なら、出目の範囲内のどの値でも成功する
    CHECK_UNARY(SnatcherBodyChange::is_successful(power, 0, 1));
    CHECK_UNARY(SnatcherBodyChange::is_successful(power, 0, 60));

    // 抵抗が自分の力を上回るなら、どの出目でも失敗する
    for (auto roll = 1; roll <= power; roll++) {
        CHECK_UNARY_FALSE(SnatcherBodyChange::is_successful(power, 120, roll));
    }

    // 出目が範囲外 (1未満、または力を超える) の値は成功にしない
    CHECK_UNARY_FALSE(SnatcherBodyChange::is_successful(power, 0, 0));
    CHECK_UNARY_FALSE(SnatcherBodyChange::is_successful(power, 0, power + 1));
}

// レベルが高いほど、強い相手に憑依しやすい
TEST_CASE("SnatcherBodyChange: a higher level makes a stronger target easier to take over")
{
    // 最大HPの1/5まで弱らせたレベル59の通常モンスターに対する、出目ごとの成功を全て数える
    const auto count_successes = [](int player_level) {
        const auto power = SnatcherBodyChange::calc_power(player_level, false, false);
        const auto resistance = SnatcherBodyChange::calc_resistance(59, 20, 100, false);
        auto successes = 0;
        for (auto roll = 1; roll <= power; roll++) {
            if (SnatcherBodyChange::is_successful(power, resistance, roll)) {
                successes++;
            }
        }

        return static_cast<double>(successes) / power;
    };

    CHECK_LT(count_successes(10), count_successes(20));
    CHECK_LT(count_successes(20), count_successes(40));
    CHECK_GT(count_successes(50), 0.7);
}
