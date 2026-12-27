/*!
 * @file test-monster-damage.cpp
 * @brief MonsterHpLoss のテスト
 */

#include "monster/monster-damage.h"
#include <doctest/doctest.h>

TEST_CASE("MonsterHpLoss counts the damage for a surviving monster")
{
    CHECK_EQ(MonsterHpLoss::calc(100, 40), 40);
    CHECK_EQ(MonsterHpLoss::calc(100, 100), 100);
    CHECK_EQ(MonsterHpLoss::calc(100, 0), 0);
}

TEST_CASE("MonsterHpLoss counts only the remaining HP for a killed monster")
{
    CHECK_EQ(MonsterHpLoss::calc(30, 31), 30);
    CHECK_EQ(MonsterHpLoss::calc(30, 500), 30);
    CHECK_EQ(MonsterHpLoss::calc(0, 5), 0);
}

TEST_CASE("MonsterHpLoss never returns a negative value")
{
    CHECK_EQ(MonsterHpLoss::calc(50, -30), 0);
    CHECK_EQ(MonsterHpLoss::calc(-1, 10), 0);
}
