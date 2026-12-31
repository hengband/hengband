/*!
 * @file projection-path-calculator.h
 * @brief 魔法や射撃の軌道の計算と、射線が通るかの判定の宣言
 */

#pragma once

#include "util/point-2d.h"
#include <cstdint>
#include <vector>

class FloorType;
class ProjectionPath {
public:
    using pp_const_iterator = std::vector<Pos2D>::const_iterator;

    ProjectionPath(const FloorType &floor, int range, const Pos2D &pos_src, const Pos2D &pos_dst);
    ProjectionPath(const FloorType &floor, int range, const Pos2D &p_pos, const Pos2D &pos_src, const Pos2D &pos_dst, uint32_t flag);
    pp_const_iterator begin() const;
    pp_const_iterator end() const;
    const Pos2D &front() const;
    const Pos2D &back() const;
    const Pos2D &operator[](int num) const;
    int path_num() const;

private:
    std::vector<Pos2D> positions;
};

bool projectable(const FloorType &floor, const Pos2D &pos_src, const Pos2D &pos_dst);
bool has_los_and_projectable(const FloorType &floor, const Pos2D &p_pos, const Pos2D &pos);
