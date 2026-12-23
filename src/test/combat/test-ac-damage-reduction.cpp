/*!
 * @file test-ac-damage-reduction.cpp
 * @brief AC による打撃のダメージの軽減と、痛恨の一撃のダメージの計算のテスト
 */

#include "combat/ac-damage-reduction.h"
#include <doctest/doctest.h>

TEST_CASE("reduce_damage_by_ac reduces damage in proportion to AC")
{
    CHECK_EQ(reduce_damage_by_ac(100, 0), 100);
    CHECK_EQ(reduce_damage_by_ac(100, 50), 80);
    CHECK_EQ(reduce_damage_by_ac(100, 150), 40);
    CHECK_EQ(reduce_damage_by_ac(37, 100), 23); // 端数は軽減の分を切り捨てる
}

TEST_CASE("reduce_damage_by_ac caps AC at 150")
{
    CHECK_EQ(reduce_damage_by_ac(100, 149), 41);
    CHECK_EQ(reduce_damage_by_ac(100, 151), 40);
    CHECK_EQ(reduce_damage_by_ac(100, 300), 40);
}

TEST_CASE("reduce_damage_by_ac increases damage with negative AC")
{
    CHECK_EQ(reduce_damage_by_ac(100, -50), 120);
}

TEST_CASE("calc_superhurt_damage doubles the damage reduced by AC")
{
    CHECK_EQ(calc_superhurt_damage(100, 0), 200);
    CHECK_EQ(calc_superhurt_damage(100, 50), 160);
    CHECK_EQ(calc_superhurt_damage(100, 124), 102);
}

TEST_CASE("calc_superhurt_damage never falls below the damage before the reduction")
{
    CHECK_EQ(calc_superhurt_damage(100, 125), 100);
    CHECK_EQ(calc_superhurt_damage(100, 140), 100);
    CHECK_EQ(calc_superhurt_damage(100, 150), 100);
    CHECK_EQ(calc_superhurt_damage(100, 300), 100);
}
