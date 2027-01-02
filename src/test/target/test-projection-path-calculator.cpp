/*!
 * @file test-projection-path-calculator.cpp
 * @brief 射線が通るかの判定のテスト
 */

#include "effect/spells-effect-util.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monster-entity.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "target/projection-path-calculator.h"
#include "test/scoped-restore.h"
#include "util/finalizer.h"
#include <doctest/doctest.h>
#include <memory>

TEST_CASE("has_los_and_projectable requires both line of sight and line of fire")
{
    auto &terrains = TerrainList::get_instance();
    const auto old_size = terrains.size();
    const auto restore_terrains = util::make_finalizer([&terrains, old_size] { terrains.resize(old_size); });
    const auto restore_range = test::scoped_restore(project_length);
    project_length = 0;
    terrains.resize(old_size + 2);
    const auto plain_id = static_cast<short>(old_size);
    const auto wall_id = static_cast<short>(old_size + 1);
    auto &plain = terrains.get_terrain(plain_id);
    plain.flags.clear();
    plain.flags.set(TerrainCharacteristics::PROJECTION);
    terrains.get_terrain(wall_id).flags.clear();

    auto floor_unique = std::make_unique<FloorType>();
    auto &floor = *floor_unique;
    floor.height = 5;
    floor.width = 9;
    for (const auto &pos : floor.get_area()) {
        floor.get_grid(pos).feat = plain_id;
    }

    constexpr Pos2D p_pos(2, 1);
    constexpr Pos2D pos_wall(2, 4);
    constexpr Pos2D pos_target(2, 7);

    SUBCASE("neither is blocked")
    {
        floor.set_view_at(pos_target);
        CHECK_UNARY(has_los_and_projectable(floor, p_pos, pos_target));
    }

    SUBCASE("only the line of sight is blocked")
    {
        CHECK_UNARY(projectable(floor, p_pos, pos_target));
        CHECK_UNARY_FALSE(has_los_and_projectable(floor, p_pos, pos_target));
    }

    SUBCASE("only the line of fire is blocked")
    {
        floor.set_view_at(pos_target);
        floor.get_grid(pos_wall).feat = wall_id;
        CHECK_UNARY_FALSE(projectable(floor, p_pos, pos_target));
        CHECK_UNARY_FALSE(has_los_and_projectable(floor, p_pos, pos_target));
    }
}
