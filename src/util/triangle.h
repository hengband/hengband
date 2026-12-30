/*!
 * @file triangle.h
 * @brief 平面マップ上の三角形を表すクラスの定義
 */

#pragma once

#include "util/point-2d.h"

/*!
 * @brief 3 つの座標を頂点とする三角形
 */
class Triangle {
public:
    Triangle(const Pos2D &vertex1, const Pos2D &vertex2, const Pos2D &vertex3);

    bool is_degenerate() const;
    bool contains(const Pos2D &pos) const;
    Rect2D get_bounding_area() const;

private:
    Pos2D vertex1;
    Pos2D vertex2;
    Pos2D vertex3;
    int orientation; //!< 頂点の並びの向き。正負が向きを表し、0 なら 3 点は一直線上にある
};
