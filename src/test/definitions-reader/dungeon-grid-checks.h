#pragma once

#include "definitions-reader/dungeon-grid.h"
#include <doctest/doctest.h>

namespace test {

/*!
 * @brief 固定マップの1マスの指定 (dungeon_grid) の全項目が一致することを確かめる
 * @param actual 確かめる指定
 * @param expected 期待する指定
 */
inline void check_same_grid(const dungeon_grid &actual, const dungeon_grid &expected)
{
    CHECK_EQ(actual.feature, expected.feature);
    CHECK_EQ(actual.monster, expected.monster);
    CHECK_EQ(actual.object, expected.object);
    CHECK_EQ(actual.ego, expected.ego);
    CHECK_EQ(actual.artifact, expected.artifact);
    CHECK_EQ(actual.trap, expected.trap);
    CHECK_EQ(actual.cave_info, expected.cave_info);
    CHECK_EQ(actual.special, expected.special);
    CHECK_EQ(actual.random, expected.random);
}

}
