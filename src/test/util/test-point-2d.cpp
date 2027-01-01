/*!
 * @file test-point-2d.cpp
 * @brief 直線上の次の座標を求める計算のテスト
 */

#include "util/point-2d.h"

#include <doctest/doctest.h>

TEST_CASE("calc_next_on_line stays put when the line has no direction")
{
    const Pos2D current(3, 4);
    const Pos2D same(1, 1);
    const auto next = current.calc_next_on_line(same, same);

    CHECK_EQ(next.y, current.y);
    CHECK_EQ(next.x, current.x);
}

TEST_CASE("calc_next_on_line advances one step on a straight axis")
{
    SUBCASE("Horizontal")
    {
        const auto next = Pos2D(0, 2).calc_next_on_line(Pos2D(0, 0), Pos2D(0, 5));
        CHECK_EQ(next.y, 0);
        CHECK_EQ(next.x, 3);
    }

    SUBCASE("Vertical")
    {
        const auto next = Pos2D(2, 0).calc_next_on_line(Pos2D(0, 0), Pos2D(5, 0));
        CHECK_EQ(next.y, 3);
        CHECK_EQ(next.x, 0);
    }

    SUBCASE("Toward a smaller coordinate")
    {
        const auto next = Pos2D(5, 5).calc_next_on_line(Pos2D(5, 5), Pos2D(0, 5));
        CHECK_EQ(next.y, 4);
        CHECK_EQ(next.x, 5);
    }
}

TEST_CASE("calc_next_on_line rounds the minor axis the same way as before")
{
    const Pos2D from(0, 0);
    const Pos2D to(5, 2);
    const auto first = Pos2D(0, 0).calc_next_on_line(from, to);
    CHECK_EQ(first.y, 1);
    CHECK_EQ(first.x, 0);

    const auto second = first.calc_next_on_line(from, to);
    CHECK_EQ(second.y, 2);
    CHECK_EQ(second.x, 1);
}

TEST_CASE("calc_next_on_line steps the minor axis backward")
{
    const Pos2D from(0, 5);
    const Pos2D to(4, 0);
    const auto first = Pos2D(0, 5).calc_next_on_line(from, to);
    CHECK_EQ(first.y, 1);
    CHECK_EQ(first.x, 4);

    const auto second = first.calc_next_on_line(from, to);
    CHECK_EQ(second.y, 2);
    CHECK_EQ(second.x, 3);
}
