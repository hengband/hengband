/*!
 * @file targetable-monster-finder.h
 * @brief 対象に選んだマスから、狙えるモンスターを探す処理の定義
 */

#pragma once

#include "util/point-2d.h"
#include <tl/optional.hpp>

class FloorType;
class TargetableMonsterFinder {
public:
    static tl::optional<short> find(const FloorType &floor, const Pos2D &p_pos, const Pos2D &pos);
};
