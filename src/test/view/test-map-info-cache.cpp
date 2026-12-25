#include "game-option/map-screen-options.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-configs.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "term/term-color-types.h"
#include "test/scoped-restore.h"
#include "util/finalizer.h"
#include "view/display-map.h"
#include "view/map-info-cache.h"
#include "world/world.h"
#include <doctest/doctest.h>
#include <memory>
#include <vector>

TEST_CASE("MapInfoCache recomputes only the grids invalidated")
{
    auto &terrains = TerrainList::get_instance();
    auto &configs = TerrainConfigs::get_instance();
    auto &world = AngbandWorld::get_instance();
    auto &dur = DeferredUpdateRequests::get_instance();
    const auto old_size = terrains.size();
    const auto saved_config_count = configs.size();
    std::vector<std::flat_map<FeatureLighting, DisplaySymbol>> saved_configs;
    saved_configs.reserve(saved_config_count);
    for (const auto &config : configs) {
        saved_configs.push_back(config.get_symbols());
    }
    const auto restore_options = test::scoped_restore(view_hidden_walls, view_unsafe_walls, view_unsafe_grids, view_special_lite, view_granite_lite, display_autopick);
    auto &cache = MapInfoCache::get_instance();
    const auto restore = util::make_finalizer([&terrains, &configs, &world, &dur, &cache, old_size, saved_config_count, saved_configs, wild = world.is_wild_mode(), has_map = dur.has(MainWindowRedrawingFlag::MAP)] {
        terrains.resize(old_size);
        configs.resize(saved_config_count);
        for (size_t i = 0; i < saved_configs.size(); ++i) {
            configs.get_symbols(static_cast<short>(i)) = saved_configs[i];
        }
        world.set_wild_mode(wild);
        if (has_map) {
            dur.set_flag(MainWindowRedrawingFlag::MAP);
        } else {
            dur.reset_flag(MainWindowRedrawingFlag::MAP);
        }

        // このテストのフロアから求めた結果を、ほかのテストで使わせない
        cache.invalidate_all();
    });

    // 床と壁の地形を足す。どちらも記憶していれば表示される
    terrains.resize(old_size + 2);
    const auto floor_id = static_cast<short>(old_size);
    const auto wall_id = static_cast<short>(old_size + 1);
    const auto define_terrain = [&terrains](short id, TerrainCharacteristics characteristic, char character) {
        auto &terrain = terrains.get_terrain(id);
        terrain.idx = id;
        terrain.mimic = id;
        terrain.flags.clear();
        terrain.flags.set(characteristic).set(TerrainCharacteristics::REMEMBER);
        auto &symbols = TerrainConfigs::get_instance().get_symbols(terrain.idx);
        for (const auto lighting : FEATURE_LIGHTINGS) {
            symbols.at(lighting) = { TERM_WHITE, character };
        }
    };
    define_terrain(floor_id, TerrainCharacteristics::LOS, '.');
    define_terrain(wall_id, TerrainCharacteristics::WALL, '#');

    // 壁の表示と照明による色の変化がほかのグリッドやプレイヤーの位置に左右されないようにする
    view_hidden_walls = true;
    view_unsafe_walls = true;
    view_unsafe_grids = false;
    view_special_lite = false;
    view_granite_lite = false;
    world.set_wild_mode(false);
    dur.reset_flag(MainWindowRedrawingFlag::MAP);
    display_autopick.clear();

    auto floor_unique = std::make_unique<FloorType>();
    auto *const floor_ptr = floor_unique.get();
    floor_ptr->width = 5;
    floor_ptr->height = 4;
    for (auto y = 0; y < MAX_HGT; y++) {
        for (auto x = 0; x < MAX_WID; x++) {
            auto &grid = floor_ptr->get_grid({ y, x });
            grid.feat = floor_id;
            grid.info = CAVE_MARK;
        }
    }

    // プレイヤーの記号は種族の表を引くので、プレイヤーはフロアの外に置く
    auto player_unique = std::make_unique<PlayerType>();
    auto &player = *player_unique;
    auto *const player_ptr = &player;
    player.current_floor_ptr = floor_ptr;
    player.y = 100;
    player.x = 100;

    const auto character_at = [&cache, &player, &player_ptr](const Pos2D &pos) {
        return cache.get(player_ptr, MapVisibilityContext(player), pos).symbol_foreground.character;
    };
    cache.prepare(player);
    REQUIRE_EQ(character_at({ 1, 2 }), '.');

    SUBCASE("Grids keep the previous result until invalidated")
    {
        floor_ptr->get_grid({ 1, 2 }).feat = wall_id;
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), '.');

        cache.invalidate({ 1, 2 });
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), '#');
    }

    SUBCASE("A stored result is returned without recomputing")
    {
        CHECK_UNARY(cache.store({ 1, 2 }, { { TERM_WHITE, 'X' }, {} }));
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), 'X');
    }

    SUBCASE("store() reports whether the stored result differs from a valid one")
    {
        const auto symbol_pair = cache.get(player_ptr, MapVisibilityContext(player), { 1, 2 });
        CHECK_UNARY_FALSE(cache.store({ 1, 2 }, symbol_pair));
        CHECK_UNARY(cache.store({ 1, 2 }, { { TERM_WHITE, 'X' }, {} }));
        cache.invalidate({ 1, 2 });
        CHECK_UNARY(cache.store({ 1, 2 }, { { TERM_WHITE, 'X' }, {} }));
    }

    SUBCASE("All grids are recomputed after invalidate_all()")
    {
        floor_ptr->get_grid({ 1, 2 }).feat = wall_id;
        cache.invalidate_all();
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), '#');
    }

    SUBCASE("A pending map redraw request recomputes all grids")
    {
        floor_ptr->get_grid({ 1, 2 }).feat = wall_id;
        dur.set_flag(MainWindowRedrawingFlag::MAP);
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), '#');
    }

    SUBCASE("Results are neither used nor stored while displaying autopick targets")
    {
        display_autopick.set(AutopickMethod::ITEM_DISPLAY);
        floor_ptr->get_grid({ 1, 2 }).feat = wall_id;
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), '#');
        CHECK_UNARY_FALSE(cache.store({ 1, 2 }, { { TERM_WHITE, 'X' }, {} }));

        // 表示中に覚えようとしたグリッドは、覚えていた結果も使わずに求め直す
        display_autopick.clear();
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), '#');
    }

    SUBCASE("A floor size change rebuilds the cache")
    {
        floor_ptr->width = 7;
        floor_ptr->height = 6;
        floor_ptr->get_grid({ 1, 2 }).feat = wall_id;
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 2 }), '#');
    }

    SUBCASE("Grids outside the floor are ignored")
    {
        // 範囲を確かめずに添字を求めると、(0, 5) は (1, 0) と同じ添字になる
        REQUIRE_EQ(character_at({ 1, 0 }), '.');
        floor_ptr->get_grid({ 1, 0 }).feat = wall_id;
        cache.store({ 0, 5 }, { { TERM_WHITE, 'X' }, {} });
        cache.invalidate({ 0, 5 });
        cache.prepare(player);
        CHECK_EQ(character_at({ 1, 0 }), '.');
    }
}
