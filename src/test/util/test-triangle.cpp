/*!
 * @file test-triangle.cpp
 * @brief Triangle のテスト
 */

#include "util/triangle.h"
#include <doctest/doctest.h>
#include <string>

namespace {
/*!
 * @brief 三角形を囲む長方形を、内側の座標を # として描く
 * @param triangle 三角形
 * @return 行ごとに改行で区切った図
 */
std::string draw(const Triangle &triangle)
{
    const auto area = triangle.get_bounding_area();
    std::string figure;
    for (const auto &pos : area) {
        figure += triangle.contains(pos) ? '#' : '.';
        if (pos.x == area.bottom_right.x) {
            figure += '\n';
        }
    }
    return figure;
}
}

TEST_CASE("Triangle::contains returns true inside the triangle and on its edges")
{
    const Triangle triangle({ 1, 2 }, { 1, 6 }, { 5, 2 });

    CHECK_EQ(draw(triangle), "#####\n####.\n###..\n##...\n#....\n");
}

TEST_CASE("Triangle::contains does not depend on the order of the vertices")
{
    const Pos2D pos1(3, 10);
    const Pos2D pos2(8, 4);
    const Pos2D pos3(10, 13);
    const auto expected = draw(Triangle(pos1, pos2, pos3));

    CHECK_EQ(draw(Triangle(pos2, pos3, pos1)), expected);
    CHECK_EQ(draw(Triangle(pos3, pos1, pos2)), expected);
    CHECK_EQ(draw(Triangle(pos3, pos2, pos1)), expected);
    CHECK_EQ(draw(Triangle(pos2, pos1, pos3)), expected);
    CHECK_EQ(draw(Triangle(pos1, pos3, pos2)), expected);
}

TEST_CASE("Triangle::contains returns false outside the bounding area")
{
    const Triangle triangle({ 1, 2 }, { 1, 6 }, { 5, 2 });

    CHECK_UNARY_FALSE(triangle.contains({ 0, 2 }));
    CHECK_UNARY_FALSE(triangle.contains({ 1, 1 }));
    CHECK_UNARY_FALSE(triangle.contains({ 1, 7 }));
    CHECK_UNARY_FALSE(triangle.contains({ 6, 2 }));
}

TEST_CASE("Triangle is degenerate when the vertices are collinear")
{
    const Triangle triangle({ 1, 1 }, { 2, 2 }, { 4, 4 });

    CHECK_UNARY(triangle.is_degenerate());
    CHECK_UNARY_FALSE(triangle.contains({ 2, 2 }));
    CHECK_UNARY_FALSE(Triangle({ 1, 1 }, { 2, 2 }, { 4, 5 }).is_degenerate());
}

TEST_CASE("Triangle::get_bounding_area encloses all the vertices")
{
    const auto area = Triangle({ 3, 10 }, { 8, 4 }, { 10, 13 }).get_bounding_area();

    CHECK_EQ(area.top_left, Pos2D(3, 4));
    CHECK_EQ(area.bottom_right, Pos2D(10, 13));
}
