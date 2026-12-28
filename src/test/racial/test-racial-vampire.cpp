/*!
 * @file test-racial-vampire.cpp
 * @brief 隣のモンスターから生命力を吸う処理の値のテスト
 */

#include "player/digestion-processor.h"
#include "racial/racial-vampire.h"
#include <doctest/doctest.h>

TEST_CASE("VampiricDrain::get_damage is twice the level")
{
    CHECK_EQ(VampiricDrain::get_damage(1), 2);
    CHECK_EQ(VampiricDrain::get_damage(9), 18);
    CHECK_EQ(VampiricDrain::get_damage(30), 60);
    CHECK_EQ(VampiricDrain::get_damage(50), 100);
}

TEST_CASE("VampiricDrain::calc_food gains a hundred per damage up to one ration")
{
    CHECK_EQ(VampiricDrain::calc_food(1000, 0), 1000);
    CHECK_EQ(VampiricDrain::calc_food(1000, 18), 2800);
    CHECK_EQ(VampiricDrain::calc_food(1000, 49), 5900);
    CHECK_EQ(VampiricDrain::calc_food(1000, 50), 6000);
    CHECK_EQ(VampiricDrain::calc_food(1000, 100), 6000);
}

TEST_CASE("VampiricDrain::calc_food never reaches the gorged threshold")
{
    CHECK_EQ(VampiricDrain::calc_food(PY_FOOD_FULL, 100), PY_FOOD_MAX - 1);
    CHECK_EQ(VampiricDrain::calc_food(PY_FOOD_MAX - 5001, 100), PY_FOOD_MAX - 1);
    CHECK_EQ(VampiricDrain::calc_food(PY_FOOD_MAX - 5002, 100), PY_FOOD_MAX - 2);
    CHECK_EQ(VampiricDrain::calc_food(PY_FOOD_MAX - 1, 1), PY_FOOD_MAX - 1);
}
