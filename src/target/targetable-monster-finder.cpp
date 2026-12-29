/*!
 * @file targetable-monster-finder.cpp
 * @brief 対象に選んだマスから、狙えるモンスターを探す処理の実装
 */

#include "target/targetable-monster-finder.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "target/projection-path-calculator.h"

/*!
 * @brief 対象に選んだマスにいる、プレイヤーから狙えるモンスターを探す
 * @param floor フロアへの参照
 * @param p_pos プレイヤーの座標
 * @param pos 対象に選んだマスの座標
 * @return モンスターの番号。モンスターがいないとき、視線か射線が通らないときはtl::nullopt
 */
tl::optional<short> TargetableMonsterFinder::find(const FloorType &floor, const Pos2D &p_pos, const Pos2D &pos)
{
    const auto &grid = floor.get_grid(pos);
    if (!grid.has_monster() || !grid.has_los() || !projectable(floor, p_pos, pos)) {
        return tl::nullopt;
    }

    return grid.m_idx;
}
