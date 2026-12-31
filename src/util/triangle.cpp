/*!
 * @file triangle.cpp
 * @brief 平面マップ上の三角形を表すクラスの実装
 */

#include "util/triangle.h"
#include <algorithm>

namespace {
/*!
 * @brief ある座標から見た 2 点の並びの向きを、外積で求める
 * @param origin 基準の座標
 * @param pos1 点1
 * @param pos2 点2
 * @return 正負が並びの向きを表す値。3 点が一直線上にあれば 0
 */
int calc_orientation(const Pos2D &origin, const Pos2D &pos1, const Pos2D &pos2)
{
    const auto vec1 = pos1 - origin;
    const auto vec2 = pos2 - origin;
    return vec1.x * vec2.y - vec1.y * vec2.x;
}
}

/*!
 * @brief 3 つの頂点から三角形を作る
 * @param vertex1 頂点1
 * @param vertex2 頂点2
 * @param vertex3 頂点3
 */
Triangle::Triangle(const Pos2D &vertex1, const Pos2D &vertex2, const Pos2D &vertex3)
    : vertex1(vertex1)
    , vertex2(vertex2)
    , vertex3(vertex3)
    , orientation(calc_orientation(vertex3, vertex1, vertex2))
{
}

/*!
 * @brief 3 つの頂点が一直線上にあり、三角形になっていないかを判定する
 * @return 一直線上にあるならtrue
 */
bool Triangle::is_degenerate() const
{
    return this->orientation == 0;
}

/*!
 * @brief 座標が三角形の内側にあるかを判定する
 * @param pos 判定する座標
 * @return 内側または辺の上にあるならtrue。三角形になっていなければ常にfalse
 */
bool Triangle::contains(const Pos2D &pos) const
{
    if (this->is_degenerate()) {
        return false;
    }

    const auto is_inside = [this, &pos](const Pos2D &pos1, const Pos2D &pos2) {
        const auto side = calc_orientation(pos, pos1, pos2);
        return (this->orientation > 0) ? (side >= 0) : (side <= 0);
    };
    return is_inside(this->vertex1, this->vertex2) && is_inside(this->vertex2, this->vertex3) && is_inside(this->vertex3, this->vertex1);
}

/*!
 * @brief 三角形を囲む最小の長方形を求める
 * @return 3 つの頂点をすべて含む最小の長方形
 */
Rect2D Triangle::get_bounding_area() const
{
    const auto [min_y, max_y] = std::minmax({ this->vertex1.y, this->vertex2.y, this->vertex3.y });
    const auto [min_x, max_x] = std::minmax({ this->vertex1.x, this->vertex2.x, this->vertex3.x });
    return { min_y, min_x, max_y, max_x };
}
