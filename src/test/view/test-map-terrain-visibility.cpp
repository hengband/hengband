#include "game-option/map-screen-options.h"
#include "system/floor/floor-info.h"
#include "system/gamevalue.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-configs.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "term/term-color-types.h"
#include "test/scoped-restore.h"
#include "timed-effect/timed-effects.h"
#include "util/finalizer.h"
#include "view/display-map.h"
#include "world/world.h"
#include <doctest/doctest.h>
#include <vector>

TEST_CASE("Map terrain observations do not disclose stale knowledge or darkness")
{
    auto &terrains = TerrainList::get_instance();
    auto &terrain_configs = TerrainConfigs::get_instance();
    auto &world = AngbandWorld::get_instance();
    const auto old_size = terrains.size();
    const auto saved_config_count = terrain_configs.size();
    std::vector<std::flat_map<FeatureLighting, DisplaySymbol>> saved_configs;
    saved_configs.reserve(saved_config_count);
    for (const auto &config : terrain_configs) {
        saved_configs.push_back(config.get_symbols());
    }
    const auto restore_options = test::scoped_restore(view_hidden_walls, view_special_lite, view_yellow_lite, view_bright_lite, view_granite_lite);
    const auto restore = util::make_finalizer([&terrains, &terrain_configs, &world, old_size, saved_config_count, saved_configs, wild = world.is_wild_mode()] {
        terrains.resize(old_size);
        terrain_configs.resize(saved_config_count);
        for (size_t i = 0; i < saved_configs.size(); ++i) {
            terrain_configs.get_symbols(static_cast<short>(i)) = saved_configs[i];
        }
        world.set_wild_mode(wild);
    });
    terrains.resize(old_size + 2);
    const auto floor_id = static_cast<short>(old_size);
    const auto wall_id = static_cast<short>(old_size + 1);
    auto &plain = terrains.get_terrain(floor_id);
    plain.idx = floor_id;
    plain.mimic = floor_id;
    plain.flags.clear();
    plain.flags.set(TerrainCharacteristics::FLOOR).set(TerrainCharacteristics::LOS).set(TerrainCharacteristics::PROJECTION);
    auto &wall = terrains.get_terrain(wall_id);
    wall.idx = wall_id;
    wall.mimic = wall_id;
    wall.flags.clear();
    wall.flags.set(TerrainCharacteristics::WALL).set(TerrainCharacteristics::REMEMBER);
    // 大きい ID を先に確保する。後から ensure するとベクタが再確保され、先の参照が無効になる。
    terrain_configs.get_symbols(wall_id);
    auto &plain_symbols = terrain_configs.get_symbols(floor_id);
    auto &wall_symbols = terrain_configs.get_symbols(wall_id);
    world.set_wild_mode(false);
    view_hidden_walls = false;
    auto floor_unique = std::make_unique<FloorType>();
    auto &floor = *floor_unique;
    floor.width = 5;
    floor.height = 5;
    auto player_unique = std::make_unique<PlayerType>();
    auto &player = *player_unique;
    player.current_floor_ptr = &floor;
    for (const auto &pos : floor.get_area()) {
        auto &grid = floor.get_grid(pos);
        grid.feat = floor_id;
        grid.mimic = 0;
        grid.info = 0;
    }
    const Pos2D pos{ 2, 2 };
    auto &grid = floor.get_grid(pos);
    // 全マスを、覚えている壁にする
    const auto fill_with_marked_walls = [&floor, wall_id] {
        for (const auto &pos_fill : floor.get_area()) {
            auto &grid_fill = floor.get_grid(pos_fill);
            grid_fill.feat = wall_id;
            grid_fill.info = CAVE_MARK;
        }
    };

    SUBCASE("Observation, leaving torchlight, and observing again")
    {
        grid.info = CAVE_VIEW | CAVE_LITE | CAVE_KNOWN;
        CHECK_UNARY(is_map_terrain_visible(player, pos));
        grid.info = CAVE_KNOWN;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
        grid.info |= CAVE_MARK;
        CHECK_UNARY(is_map_terrain_visible(player, pos));
        grid.info &= ~CAVE_MARK;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
        grid.info |= CAVE_VIEW | CAVE_LITE;
        CHECK_UNARY(is_map_terrain_visible(player, pos));
    }
    SUBCASE("Unseen wall removal does not reveal a new passage")
    {
        grid.feat = wall_id;
        grid.info = CAVE_MARK | CAVE_KNOWN;
        CHECK_UNARY(is_map_terrain_visible(player, pos));
        grid.feat = floor_id;
        grid.info &= ~CAVE_MARK;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
    }
    SUBCASE("Monster darkness, noctovision and blindness follow map rendering")
    {
        grid.info = CAVE_MARK | CAVE_KNOWN | CAVE_VIEW | CAVE_MNDK;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
        player.see_nocto = 1;
        CHECK_UNARY(is_map_terrain_visible(player, pos));
        player.effects()->blindness().set(10);
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
        player.effects()->blindness().set(0);
        player.see_nocto = 0;
        grid.info |= CAVE_LITE;
        CHECK_UNARY(is_map_terrain_visible(player, pos));
        grid.info &= ~CAVE_LITE;
        world.set_wild_mode(true);
        CHECK_UNARY(is_map_terrain_visible(player, pos));
    }
    SUBCASE("Remembered transparent terrain is hidden by darkness but walls remain")
    {
        plain.flags.set(TerrainCharacteristics::REMEMBER);
        grid.info = CAVE_MARK | CAVE_VIEW | CAVE_MNDK;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
        player.effects()->blindness().set(10);
        CHECK_UNARY(is_map_terrain_visible(player, pos));
        player.effects()->blindness().set(0);
        grid.feat = wall_id;
        CHECK_UNARY(is_map_terrain_visible(player, pos));
        for (const auto &neighbor : floor.get_area()) {
            floor.get_grid(neighbor).feat = wall_id;
        }
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
    }
    SUBCASE("Walls next to the outer wall count only open grids inside it")
    {
        fill_with_marked_walls();
        // 外周より内側のマスで、外周に接しているもの
        const Pos2D pos_edge{ 1, 1 };
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos_edge));
        // 外周のマスが開いていても見せない
        floor.get_grid({ 0, 0 }).feat = floor_id;
        floor.get_grid({ 0, 2 }).feat = floor_id;
        floor.get_grid({ 2, 0 }).feat = floor_id;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos_edge));
        // 外周より内側のマスが開いていれば見せる
        floor.get_grid({ 2, 2 }).feat = floor_id;
        CHECK_UNARY(is_map_terrain_visible(player, pos_edge));
        // 外周のマス自体の判定でも、フロアの外と外周のマスは開いているとみなさない
        floor.get_grid({ 2, 2 }).feat = wall_id;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, { 0, 1 }));
        floor.get_grid({ 1, 2 }).feat = floor_id;
        CHECK_UNARY(is_map_terrain_visible(player, { 0, 1 }));
    }
    SUBCASE("Walls on both sides of the inner area boundary count the right neighbours")
    {
        fill_with_marked_walls();
        // 外周から 2 マス以上内側のマス (5x5 では中央だけ)
        const Pos2D pos_inner{ 2, 2 };
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos_inner));
        floor.get_grid({ 1, 1 }).feat = floor_id;
        CHECK_UNARY(is_map_terrain_visible(player, pos_inner));
        floor.get_grid({ 1, 1 }).feat = wall_id;
        // 右下で外周に接しているマスは、開いている外周のマスを数えない
        const Pos2D pos_edge{ 3, 3 };
        for (const auto &pos_outer : { Pos2D{ 4, 2 }, Pos2D{ 4, 3 }, Pos2D{ 4, 4 }, Pos2D{ 3, 4 }, Pos2D{ 2, 4 } }) {
            floor.get_grid(pos_outer).feat = floor_id;
        }
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos_edge));
        floor.get_grid({ 2, 2 }).feat = floor_id;
        CHECK_UNARY(is_map_terrain_visible(player, pos_edge));
    }
    SUBCASE("Terrain lighting follows the map's lit / torch-lit / dark variants")
    {
        plain_symbols.at(FeatureLighting::STANDARD) = { TERM_WHITE, '.' };
        plain_symbols.at(FeatureLighting::LITE) = { TERM_YELLOW, '.' };
        plain_symbols.at(FeatureLighting::DARK) = { TERM_SLATE, '.' };
        view_special_lite = true;
        view_yellow_lite = true;
        view_bright_lite = true;
        view_granite_lite = true;
        grid.info = CAVE_MARK | CAVE_VIEW | CAVE_GLOW;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
        grid.info |= CAVE_LITE;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::LITE);
        view_yellow_lite = false;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
        view_yellow_lite = true;
        grid.info = CAVE_MARK | CAVE_GLOW;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::DARK);
        view_bright_lite = false;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
        view_special_lite = false;
        grid.info = CAVE_MARK;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
        view_special_lite = true;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::DARK);
        grid.info = 0;
        CHECK_UNARY_FALSE(is_map_terrain_visible(player, pos));
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
    }
    SUBCASE("Wilderness lighting follows the time of day and blindness")
    {
        const auto restore_turn = test::scoped_restore(world.game_turn);
        plain_symbols.at(FeatureLighting::STANDARD) = { TERM_WHITE, '.' };
        plain_symbols.at(FeatureLighting::DARK) = { TERM_SLATE, '.' };
        wall_symbols.at(FeatureLighting::STANDARD) = { TERM_WHITE, '#' };
        wall_symbols.at(FeatureLighting::DARK) = { TERM_SLATE, '#' };
        view_special_lite = true;
        view_granite_lite = true;
        world.set_wild_mode(true);
        grid.info = CAVE_MARK;
        world.game_turn = 0;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
        world.game_turn = TURNS_PER_DAY / 2;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::DARK);

        grid.feat = wall_id;
        world.game_turn = 0;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
        player.effects()->blindness().set(10);
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::DARK);
        player.effects()->blindness().set(0);
        world.game_turn = TURNS_PER_DAY / 2;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::DARK);
    }
    SUBCASE("Indistinguishable lighting symbols do not expose internal illumination")
    {
        view_special_lite = true;
        view_yellow_lite = true;
        view_bright_lite = true;
        for (const auto lighting : FEATURE_LIGHTINGS) {
            plain_symbols.at(lighting) = { TERM_L_BLUE, '~' };
        }
        for (const auto info : { CAVE_MARK | CAVE_VIEW | CAVE_GLOW, CAVE_MARK | CAVE_VIEW | CAVE_LITE, CAVE_MARK }) {
            grid.info = info;
            CHECK_UNARY(is_map_terrain_visible(player, pos));
            CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::STANDARD);
        }

        plain_symbols.at(FeatureLighting::STANDARD) = { TERM_WHITE, '.' };
        grid.info = CAVE_MARK;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::LITE);
        grid.info = CAVE_MARK | CAVE_VIEW | CAVE_LITE;
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::LITE);
    }
    SUBCASE("Monochrome display hides lighting colours but preserves distinct characters")
    {
        view_special_lite = true;
        view_yellow_lite = true;
        grid.info = CAVE_MARK | CAVE_VIEW | CAVE_LITE;
        plain_symbols.at(FeatureLighting::STANDARD) = { TERM_WHITE, '.' };
        plain_symbols.at(FeatureLighting::LITE) = { TERM_YELLOW, '.' };
        CHECK_EQ(decide_map_terrain_lighting(player, pos), FeatureLighting::LITE);
        CHECK_EQ(decide_map_terrain_lighting(player, pos, TERM_WHITE), FeatureLighting::STANDARD);
        plain_symbols.at(FeatureLighting::LITE).character = '*';
        CHECK_EQ(decide_map_terrain_lighting(player, pos, TERM_WHITE), FeatureLighting::LITE);
        CHECK_EQ(decide_map_terrain_lighting(player, pos, TERM_DARK), FeatureLighting::STANDARD);
    }
    SUBCASE("Lighting of a grid known to be visible matches the full lighting decision")
    {
        plain_symbols.at(FeatureLighting::STANDARD) = { TERM_WHITE, '.' };
        plain_symbols.at(FeatureLighting::LITE) = { TERM_YELLOW, '.' };
        plain_symbols.at(FeatureLighting::DARK) = { TERM_SLATE, '.' };
        view_special_lite = true;
        view_yellow_lite = true;
        view_bright_lite = true;
        view_granite_lite = true;
        const auto &terrain = grid.get_terrain(TerrainKind::MIMIC);
        for (const auto info : { CAVE_MARK | CAVE_VIEW | CAVE_GLOW, CAVE_MARK | CAVE_VIEW | CAVE_LITE, CAVE_MARK | CAVE_GLOW, CAVE_MARK }) {
            grid.info = info;
            const MapVisibilityContext context(player);
            REQUIRE_UNARY(is_map_terrain_visible(context, grid, terrain, pos));
            for (const auto monochrome : { tl::optional<uint8_t>{}, tl::optional<uint8_t>{ TERM_WHITE }, tl::optional<uint8_t>{ TERM_DARK } }) {
                CHECK_EQ(decide_visible_map_terrain_lighting(context, grid, terrain, pos, monochrome), decide_map_terrain_lighting(player, pos, monochrome));
            }
        }
    }
}
