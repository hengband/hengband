/*!
 * @file test-fixed-map-generator.cpp
 * @brief 固定マップ生成のテスト
 */

#include "definitions-reader/dungeon-grid.h"
#include "definitions-reader/parse-error-types.h"
#include "definitions-reader/quest-reader.h"
#include "definitions-reader/town-map-loader.h"
#include "definitions-reader/town-map-reader.h"
#include "definitions-reader/town-preferences-reader.h"
#include "dungeon/quest.h"
#include "floor/fixed-map-generator.h"
#include "game-option/birth-options.h"
#include "io/files-util.h"
#include "object-enchant/item-apply-magic.h"
#include "object-enchant/item-magic-applier.h"
#include "system/angband-system.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/dungeon/dungeon-list.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-fixed-map.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/enums/terrain/terrain-tag.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "target/target.h"
#include "term/z-util.h"
#include "test/definitions-reader/legend-ego-fixture.h"
#include "test/definitions-reader/parse-result-helpers.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "test/scoped-restore.h"
#include "test/scoped-rng.h"
#include "test/system/dungeon-list-test-access.h"
#include "test/system/terrain-list-test-access.h"
#include "test/temporary-json-files.h"
#include "tracking/health-bar-tracker.h"
#include "window/main-window-util.h"
#include "world/world.h"
#include <algorithm>
#include <array>
#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace test {
class FixedMapMonraceTestAccess {
public:
    FixedMapMonraceTestAccess()
        : monraces(MonraceList::get_instance())
        , monrace_configs(MonraceConfigs::get_instance())
        , monrace_populations(MonracePopulations::get_instance())
    {
        this->monraces.monraces.swap(this->saved_monraces);
        this->monraces.monraces_by_id.swap(this->saved_monraces_by_id);
        this->monrace_configs.configs.swap(this->saved_configs);
        this->monrace_populations.populations.swap(this->saved_populations);
    }

    ~FixedMapMonraceTestAccess()
    {
        this->monraces.monraces.swap(this->saved_monraces);
        this->monraces.monraces_by_id.swap(this->saved_monraces_by_id);
        this->monrace_configs.configs.swap(this->saved_configs);
        this->monrace_populations.populations.swap(this->saved_populations);
    }

    FixedMapMonraceTestAccess(const FixedMapMonraceTestAccess &) = delete;
    FixedMapMonraceTestAccess &operator=(const FixedMapMonraceTestAccess &) = delete;
    FixedMapMonraceTestAccess(FixedMapMonraceTestAccess &&) = delete;
    FixedMapMonraceTestAccess &operator=(FixedMapMonraceTestAccess &&) = delete;

private:
    MonraceList &monraces;
    MonraceList::Container saved_monraces;
    decltype(MonraceList::monraces_by_id) saved_monraces_by_id;
    MonraceConfigs &monrace_configs;
    MonraceConfigs::Container saved_configs;
    MonracePopulations &monrace_populations;
    MonracePopulations::Container saved_populations;
};
}

namespace {
struct TownMapLoadFailure {
};

void throw_town_load_failure(std::string_view)
{
    throw TownMapLoadFailure{};
}

class FixedMapState {
public:
    FixedMapState()
        : terrains(TerrainList::get_instance())
        , saved_terrains(terrains.begin(), terrains.end())
        , saved_flags(init_flags)
        , saved_panel_y(panel_row_min)
        , saved_panel_x(panel_col_min)
    {
        std::copy(std::begin(letter), std::end(letter), saved_letters.begin());
        terrains.resize(3);
        for (auto &terrain : terrains) {
            terrain.flags.clear();
        }
        terrains.get_terrain(0).tag = "NONE";
        terrains.get_terrain(1).tag = "FLOOR";
        terrains.get_terrain(2).tag = "GRANITE";
        DungeonDefinition dungeon;
        dungeon.obj_good = dungeon.obj_great = 100;
        DungeonList::get_instance().emplace(DungeonId::WILDERNESS, std::move(dungeon));
        letter['A'] = {};
        letter['A'].feature = 1;
        letter['A'].cave_info = CAVE_GLOW | CAVE_ROOM;
        letter['A'].special = 7;
        letter['B'] = {};
        letter['B'].feature = 2;
        init_flags = static_cast<init_flags_type>(0);
    }

    ~FixedMapState()
    {
        std::copy(saved_letters.begin(), saved_letters.end(), std::begin(letter));
        terrains.resize(saved_terrains.size());
        std::copy(saved_terrains.begin(), saved_terrains.end(), terrains.begin());
        init_flags = saved_flags;
        panel_row_min = saved_panel_y;
        panel_col_min = saved_panel_x;
    }

    FixedMapState(const FixedMapState &) = delete;
    FixedMapState &operator=(const FixedMapState &) = delete;
    FixedMapState(FixedMapState &&) = delete;
    FixedMapState &operator=(FixedMapState &&) = delete;

private:
    test::DungeonListTestAccess dungeon_state;
    TerrainList &terrains;
    std::vector<TerrainDefinition> saved_terrains;
    std::array<dungeon_grid, 255> saved_letters;
    decltype(init_flags) saved_flags;
    POSITION saved_panel_y;
    POSITION saved_panel_x;
};

class FixedMapFixture {
public:
    FixedMapFixture(int ymin = 3, int xmin = 4, int ymax = 8, int xmax = 7)
        : y(ymin)
        , x(xmin)
    {
        player_ptr->current_floor_ptr = floor_ptr;
        initialize_quest_generator_type(&generator, ymin, xmin, ymax, xmax, &y, &x);
    }

    FixedMapFixture(const FixedMapFixture &) = delete;
    FixedMapFixture &operator=(const FixedMapFixture &) = delete;
    FixedMapFixture(FixedMapFixture &&) = delete;
    FixedMapFixture &operator=(FixedMapFixture &&) = delete;

    FixedMapState state;
    // PlayerType と FloorType は大きいので、スタックではなくヒープに置く。
    std::unique_ptr<FloorType> floor_unique = std::make_unique<FloorType>();
    std::unique_ptr<PlayerType> player_unique = std::make_unique<PlayerType>();
    FloorType *const floor_ptr = floor_unique.get();
    PlayerType *const player_ptr = player_unique.get();
    int y;
    int x;
    qtwg_type generator{};
};

class TownFiles : public test::TemporaryJsonFiles {
public:
    TownFiles() = default;
    TownFiles(const TownFiles &) = delete;
    TownFiles &operator=(const TownFiles &) = delete;
    TownFiles(TownFiles &&) = delete;
    TownFiles &operator=(TownFiles &&) = delete;

    void write(std::string_view name, const nlohmann::json &data) const
    {
        this->write_raw(name, "// Isolated town application fixture\n" + data.dump() + '\n');
    }
};

nlohmann::json make_application_town()
{
    return {
        { "version", 3 },
        { "featureRules", { { { "symbol", "B" }, { "definition", { { "terrain", "GRANITE" }, { "caveInfo", { "ROOM" } }, { "trap", "NONE" }, { "special", 17 } } } } } },
        { "buildingRules", nlohmann::json::array() },
        { "mapVariants", { { { "when", "[EQU $LEVEL 7]" }, { "rows", { "AB", "BA" } } }, { { "when", "[EQU $LEVEL 8]" }, { "rows", { "BB", "BB" } } } } },
        { "startingPositions", { { { "when", "[EQU $LEVEL 7]" }, { "y", 1 }, { "x", 1 } }, { { "when", "[EQU $LEVEL 8]" }, { "y", 0 }, { "x", 1 } }, { { "when", "[EQU $LEVEL 7]" }, { "y", 0 }, { "x", 0 } } } },
    };
}

void write_application_town(const TownFiles &files, const nlohmann::json &town)
{
    files.write("TownPreferences.jsonc", { { "version", 1 }, { "legend", { { "A", { { "terrain", "FLOOR" }, { "caveInfo", { "MARK", "GLOW" } }, { "special", 5 } } } } } });
    files.write("TownDefinitionList.jsonc", { { "version", 1 }, { "towns", { { std::to_string(AngbandWorld::get_instance().get_town_index()), "towns/fixture.jsonc" } } } });
    files.write("towns/fixture.jsonc", town);
}

[[nodiscard]] auto scoped_quest_layout_state()
{
    auto &maps = QuestFixedMapList::get_instance();
    auto &system = AngbandSystem::get_instance();
    auto legend = maps.get_base_legend();
    const auto seed = system.get_seed_town();
    const auto previous_leaving = leaving_quest;
    maps.set_base_legend({});
    system.set_seed_town(0);
    leaving_quest = QuestId::NONE;
    return util::make_finalizer([legend = std::move(legend), seed, previous_leaving] {
        QuestFixedMapList::get_instance().set_base_legend(legend);
        AngbandSystem::get_instance().set_seed_town(seed);
        leaving_quest = previous_leaving;
    });
}
}

TEST_CASE("QuestFixedMap JSON rows preserve origin empty rows and final row width")
{
    FixedMapFixture fixture;
    const auto restore = scoped_quest_layout_state();
    QuestType quest;
    QuestFixedMap map;
    map.maps = { { "AB", "", "A", "B" } };
    map.starts = { { tl::nullopt, 2, 0 } };
    fixture.floor_ptr->quest_number = QuestId::THIEF;
    fixture.player_ptr->oldpy = 9;
    fixture.player_ptr->oldpx = 10;
    init_flags = INIT_CREATE_DUNGEON;
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 1);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][1].feat, 2);
    CHECK_EQ(fixture.floor_ptr->grid_array[1][0].feat, 0);
    CHECK_EQ(fixture.floor_ptr->grid_array[2][0].feat, 1);
    CHECK_EQ(fixture.floor_ptr->grid_array[2][1].feat, 0);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][0].feat, 2);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][1].feat, 0);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].info, (CAVE_GLOW | CAVE_ROOM));
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].special, 7);
    CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(2, 0));
    CHECK_EQ(fixture.player_ptr->oldpy, 9);
    CHECK_EQ(fixture.player_ptr->oldpx, 10);
    CHECK_EQ(fixture.floor_ptr->height, SCREEN_HGT);
    CHECK_EQ(fixture.floor_ptr->width, SCREEN_WID);
    CHECK_EQ(panel_row_min, SCREEN_HGT);
    CHECK_EQ(panel_col_min, SCREEN_WID);
    CHECK_EQ(map.maps[0][2], "A");

    map.maps = { { std::string(SCREEN_WID + 1, 'A'), "" } };
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    CHECK_EQ(fixture.floor_ptr->height, SCREEN_HGT);
    CHECK_EQ(fixture.floor_ptr->width, 0);
}

TEST_CASE("QuestFixedMap JSON retains quest specific initialization flag behavior")
{
    FixedMapFixture fixture;
    const auto restore = scoped_quest_layout_state();
    QuestType quest;
    QuestFixedMap map;
    map.maps = { { "A" } };
    map.starts = { { tl::nullopt, 2, 3 } };
    fixture.floor_ptr->height = 9;
    fixture.floor_ptr->width = 10;
    auto &grid = fixture.floor_ptr->grid_array[0][0];
    SUBCASE("without create flag rows apply but dimensions and start do not")
    {
        REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
        CHECK_EQ(grid.feat, 1);
        CHECK_EQ(grid.info, (CAVE_GLOW | CAVE_ROOM));
        CHECK_EQ(grid.special, 7);
        CHECK_EQ(fixture.floor_ptr->height, 9);
        CHECK_EQ(fixture.floor_ptr->width, 10);
        CHECK_EQ(fixture.player_ptr->oldpy, 0);
        CHECK_EQ(fixture.player_ptr->oldpx, 0);
    }
    SUBCASE("only buildings does not skip quest rows unlike town rows")
    {
        init_flags = static_cast<init_flags_type>(INIT_ONLY_BUILDINGS | INIT_CREATE_DUNGEON);
        REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
        CHECK_EQ(grid.feat, 1);
        CHECK_EQ(grid.info, (CAVE_GLOW | CAVE_ROOM));
        CHECK_EQ(grid.special, 7);
        CHECK_EQ(fixture.floor_ptr->height, SCREEN_HGT);
        CHECK_EQ(fixture.floor_ptr->width, SCREEN_WID);
        CHECK_EQ(fixture.player_ptr->oldpy, 2);
        CHECK_EQ(fixture.player_ptr->oldpx, 3);
    }
    SUBCASE("only features retains non terrain state while applying start")
    {
        init_flags = static_cast<init_flags_type>(INIT_ONLY_FEATURES | INIT_CREATE_DUNGEON);
        grid.info = CAVE_MARK;
        grid.special = 11;
        grid.mimic = 2;
        letter['A'].trap = 2;
        REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
        CHECK_EQ(grid.feat, 1);
        CHECK_EQ(grid.info, CAVE_MARK);
        CHECK_EQ(grid.special, 11);
        CHECK_EQ(grid.mimic, 2);
        CHECK_EQ(fixture.player_ptr->oldpy, 2);
        CHECK_EQ(fixture.player_ptr->oldpx, 3);
    }
}

TEST_CASE("QuestFixedMap JSON variants use town seed modulo count without changing seed")
{
    FixedMapFixture fixture;
    const auto restore = scoped_quest_layout_state();
    QuestType quest;
    QuestFixedMap map;
    map.maps = { { "A" }, { "B" }, { "AB" } };
    auto &system = AngbandSystem::get_instance();
    for (const auto seed : { 0U, 4U, 5U, 6U }) {
        system.set_seed_town(seed);
        fixture.floor_ptr->grid_array[0][1].feat = 0;
        REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
        CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, (seed % 3 == 1 ? 2 : 1));
        CHECK_EQ(fixture.floor_ptr->grid_array[0][1].feat, (seed % 3 == 2 ? 2 : 0));
        CHECK_EQ(system.get_seed_town(), seed);
    }
}

TEST_CASE("QuestFixedMap JSON start selection keeps first match last fallback and absent match behavior")
{
    FixedMapFixture fixture;
    const auto restore = scoped_quest_layout_state();
    QuestType quest;
    QuestFixedMap map;
    map.maps = { { "AB" } };
    map.starts = { { tl::nullopt, 1, 2 }, { 7, 3, 4 }, { tl::nullopt, 5, 6 }, { 7, 8, 9 } };
    fixture.floor_ptr->quest_number = QuestId::THIEF;
    init_flags = INIT_CREATE_DUNGEON;
    leaving_quest = static_cast<QuestId>(7);
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(3, 4));
    leaving_quest = static_cast<QuestId>(8);
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(5, 6));
    map.starts = { { 7, 3, 4 } };
    fixture.floor_ptr->height = 9;
    fixture.floor_ptr->width = 10;
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 1);
    CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(5, 6));
    CHECK_EQ(fixture.floor_ptr->height, 9);
    CHECK_EQ(fixture.floor_ptr->width, 10);
    map.starts.clear();
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(5, 6));
    CHECK_EQ(fixture.floor_ptr->height, 9);
}

TEST_CASE("QuestFixedMap JSON no map applies legend overrides but not selected start")
{
    FixedMapFixture fixture;
    const auto restore = scoped_quest_layout_state();
    QuestType quest;
    QuestLegendCell base;
    base.grid.feature = 2;
    base.grid.special = 13;
    QuestFixedMapList::get_instance().set_base_legend({ { 'A', base }, { 'C', base } });
    QuestFixedMap map;
    map.legend['A'].grid.feature = 1;
    map.legend['A'].grid.special = 17;
    map.starts = { { tl::nullopt, 2, 3 } };
    init_flags = INIT_CREATE_DUNGEON;
    fixture.floor_ptr->height = 9;
    fixture.floor_ptr->width = 10;
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    CHECK_EQ(letter['A'].feature, 1);
    CHECK_EQ(letter['A'].special, 17);
    CHECK_EQ(letter['C'].feature, 2);
    CHECK_EQ(letter['C'].special, 13);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 0);
    CHECK_EQ(fixture.floor_ptr->height, 9);
    CHECK_EQ(fixture.floor_ptr->width, 10);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    CHECK_EQ(fixture.player_ptr->oldpx, 0);
}

TEST_CASE("QuestFixedMap JSON fixture restores base legend seed leaving quest letters flags and panels")
{
    FixedMapFixture outer;
    const auto outer_restore = scoped_quest_layout_state();
    QuestLegendCell original;
    original.grid.feature = 2;
    original.grid.special = 19;
    QuestFixedMapList::get_instance().set_base_legend({ { 'C', original } });
    AngbandSystem::get_instance().set_seed_town(47);
    leaving_quest = QuestId::SEWER;
    init_flags = INIT_ONLY_FEATURES;
    panel_row_min = 17;
    panel_col_min = 18;
    {
        FixedMapFixture inner;
        const auto inner_restore = scoped_quest_layout_state();
        QuestType quest;
        QuestFixedMap map;
        map.legend['A'].grid.feature = 2;
        map.maps = { { "A" } };
        map.starts = { { tl::nullopt, 1, 2 } };
        init_flags = INIT_CREATE_DUNGEON;
        REQUIRE_UNARY(generate_quest_floor_from_json(inner.player_ptr, quest, map).has_value());
        CHECK_EQ(letter['A'].feature, 2);
    }
    const auto &legend = QuestFixedMapList::get_instance().get_base_legend();
    REQUIRE_EQ(legend.size(), 1);
    CHECK_EQ(legend.at('C').grid.feature, 2);
    CHECK_EQ(legend.at('C').grid.special, 19);
    CHECK_EQ(AngbandSystem::get_instance().get_seed_town(), 47);
    CHECK_EQ(leaving_quest, QuestId::SEWER);
    CHECK_EQ(letter['A'].feature, 1);
    CHECK_EQ(init_flags, INIT_ONLY_FEATURES);
    CHECK_EQ(panel_row_min, 17);
    CHECK_EQ(panel_col_min, 18);
}

TEST_CASE("FixedMapPD row uses origin clips columns and advances empty rows")
{
    FixedMapFixture fixture;
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, "ABAA").has_value());
    CHECK_EQ(fixture.y, 4);
    CHECK_EQ(fixture.x, 7);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][3].feat, 0);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][4].feat, 1);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][5].feat, 2);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][6].feat, 1);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][7].feat, 0);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][4].info, (CAVE_GLOW | CAVE_ROOM));
    CHECK_EQ(fixture.floor_ptr->grid_array[3][4].special, 7);
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, "").has_value());
    CHECK_EQ(fixture.y, 5);
    CHECK_EQ(fixture.x, 4);
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, "B").has_value());
    CHECK_EQ(fixture.y, 6);
    CHECK_EQ(fixture.x, 5);
    CHECK_EQ(fixture.floor_ptr->grid_array[5][4].feat, 2);
}

TEST_CASE("FixedMapPD only buildings leaves row and cursors untouched")
{
    FixedMapFixture fixture;
    init_flags = INIT_ONLY_BUILDINGS;
    fixture.x = 6;
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, "AB").has_value());
    CHECK_EQ(fixture.y, 3);
    CHECK_EQ(fixture.x, 6);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][4].feat, 0);
}

TEST_CASE("FixedMapPD only features preserves non terrain grid state")
{
    FixedMapFixture fixture;
    init_flags = INIT_ONLY_FEATURES;
    auto &grid = fixture.floor_ptr->grid_array[3][4];
    grid.info = CAVE_MARK;
    grid.special = 11;
    grid.mimic = 2;
    letter['A'].trap = 2;
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, "A").has_value());
    CHECK_EQ(grid.feat, 1);
    CHECK_EQ(grid.info, CAVE_MARK);
    CHECK_EQ(grid.special, 11);
    CHECK_EQ(grid.mimic, 2);
    CHECK_EQ(fixture.y, 4);
    CHECK_EQ(fixture.x, 5);
}

TEST_CASE("FixedMapPD row applies trap terrain and retains the original terrain as mimic")
{
    FixedMapFixture fixture;
    letter['A'].trap = 2;
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, "A").has_value());
    const auto &grid = fixture.floor_ptr->grid_array[3][4];
    CHECK_EQ(grid.feat, 2);
    CHECK_EQ(grid.mimic, 1);
    CHECK_EQ(grid.info, (CAVE_GLOW | CAVE_ROOM));
    CHECK_EQ(grid.special, 7);
}

TEST_CASE("FixedMapPD row handles full border empty width and bounded view")
{
    FixedMapFixture fixture(MAX_HGT - 1, MAX_WID - 1, MAX_HGT, MAX_WID);
    const std::string row = "AB";
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, std::string_view(row.data(), 1)).has_value());
    CHECK_EQ(fixture.floor_ptr->grid_array[MAX_HGT - 1][MAX_WID - 1].feat, 1);
    CHECK_EQ(fixture.y, MAX_HGT);
    CHECK_EQ(fixture.x, MAX_WID);
    fixture.y = 0;
    fixture.generator.xmin = MAX_WID;
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, "A").has_value());
    CHECK_EQ(fixture.y, 1);
    CHECK_EQ(fixture.x, MAX_WID);
}

TEST_CASE("FixedMapPD rejects unsafe row bytes before modifying grids or cursors")
{
    for (const auto byte : { 0x00, 0x1f, 0x7f, 0x80, 0xfe, 0xff }) {
        CAPTURE(byte);
        FixedMapFixture fixture;
        fixture.x = 6;
        auto &grid = fixture.floor_ptr->grid_array[3][4];
        grid.feat = 2;
        grid.info = CAVE_MARK;
        grid.special = 19;
        const auto row = "A" + std::string(1, static_cast<char>(byte));
        CHECK_EQ(test::to_error_code(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, row)), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(fixture.y, 3);
        CHECK_EQ(fixture.x, 6);
        CHECK_EQ(grid.feat, 2);
        CHECK_EQ(grid.info, CAVE_MARK);
        CHECK_EQ(grid.special, 19);
        init_flags = INIT_ONLY_BUILDINGS;
        CHECK_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, row).has_value());
        CHECK_EQ(fixture.y, 3);
        CHECK_EQ(fixture.x, 6);
    }
}

TEST_CASE("FixedMapPD accepts printable ASCII boundaries")
{
    FixedMapFixture fixture;
    letter[' '] = letter['A'];
    letter['~'] = letter['B'];
    REQUIRE_UNARY(apply_fixed_map_row(fixture.player_ptr, &fixture.generator, " ~").has_value());
    CHECK_EQ(fixture.y, 4);
    CHECK_EQ(fixture.x, 6);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][4].feat, 1);
    CHECK_EQ(fixture.floor_ptr->grid_array[3][5].feat, 2);
}

TEST_CASE("FixedMap letter accessor rejects bytes outside printable ASCII")
{
    CHECK_EQ(&fixed_map_letter_at(' '), &letter[' ']);
    CHECK_EQ(&fixed_map_letter_at('~'), &letter['~']);
    for (const auto byte : { 0x00, 0x1f, 0x7f, 0x80, 0xff }) {
        CAPTURE(byte);
        CHECK_THROWS_AS(fixed_map_letter_at(static_cast<unsigned char>(byte)), std::out_of_range);
    }
}

TEST_CASE("QuestFixedMap rejects unsafe typed symbols before writing any output")
{
    for (const auto byte : { 0x00, 0x1f, 0x7f, 0x80, 0xfe, 0xff }) {
        for (const auto *source : { "base", "legend", "map" }) {
            CAPTURE(byte);
            CAPTURE(source);
            FixedMapFixture fixture;
            const auto restore = scoped_quest_layout_state();
            QuestType quest;
            QuestFixedMap map;
            map.legend['A'].grid.feature = 2;
            map.maps = { { "A" } };
            const auto symbol = static_cast<char>(byte);
            if (std::string_view(source) == "base") {
                QuestFixedMapList::get_instance().set_base_legend({ { symbol, {} } });
            } else if (std::string_view(source) == "legend") {
                map.legend[symbol] = {};
            } else {
                map.maps = { { "A" + std::string(1, symbol) } };
            }
            CHECK_EQ(test::to_error_code(generate_quest_floor_from_json(fixture.player_ptr, quest, map)), ParseErrorType::INVALID_VALUE);
            CHECK_EQ(letter['A'].feature, 1);
            CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 0);
            CHECK_EQ(fixture.floor_ptr->height, 0);
            CHECK_EQ(fixture.player_ptr->oldpy, 0);
        }
    }
}

TEST_CASE("FixedMapPD start requires create flag and retains either old coordinate")
{
    FixedMapFixture fixture;
    fixture.floor_ptr->height = 9;
    fixture.floor_ptr->width = 10;
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 1, 2);
    CHECK_EQ(fixture.floor_ptr->height, 9);
    CHECK_EQ(fixture.floor_ptr->width, 10);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    CHECK_EQ(fixture.player_ptr->oldpx, 0);
    init_flags = INIT_CREATE_DUNGEON;
    fixture.y = SCREEN_HGT + 1;
    fixture.x = SCREEN_WID;
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 1, 2);
    CHECK_EQ(fixture.floor_ptr->height, 2 * SCREEN_HGT);
    CHECK_EQ(fixture.floor_ptr->width, SCREEN_WID);
    CHECK_EQ(panel_row_min, fixture.floor_ptr->height);
    CHECK_EQ(panel_col_min, fixture.floor_ptr->width);
    CHECK_EQ(fixture.player_ptr->oldpy, 1);
    CHECK_EQ(fixture.player_ptr->oldpx, 2);
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 3, 4);
    CHECK_EQ(fixture.player_ptr->oldpy, 1);
    CHECK_EQ(fixture.player_ptr->oldpx, 2);
    fixture.player_ptr->oldpx = 0;
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 3, 4);
    CHECK_EQ(fixture.player_ptr->oldpy, 1);
    CHECK_EQ(fixture.player_ptr->oldpx, 0);
    fixture.player_ptr->oldpy = 0;
    fixture.player_ptr->oldpx = 2;
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 3, 4);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    CHECK_EQ(fixture.player_ptr->oldpx, 2);
}

TEST_CASE("FixedMapPD start retains exact panel dimensions")
{
    FixedMapFixture fixture;
    init_flags = INIT_CREATE_DUNGEON;
    fixture.y = SCREEN_HGT;
    fixture.x = SCREEN_WID + 1;
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 2, 3);
    CHECK_EQ(fixture.player_ptr->oldpy, 2);
    CHECK_EQ(fixture.player_ptr->oldpx, 3);
    CHECK_EQ(fixture.floor_ptr->height, SCREEN_HGT);
    CHECK_EQ(fixture.floor_ptr->width, 2 * SCREEN_WID);
    CHECK_EQ(panel_row_min, fixture.floor_ptr->height);
    CHECK_EQ(panel_col_min, fixture.floor_ptr->width);
}

TEST_CASE("FixedMapPD quest start updates current position rather than old position")
{
    FixedMapFixture fixture;
    init_flags = INIT_CREATE_DUNGEON;
    fixture.floor_ptr->quest_number = static_cast<QuestId>(1);
    fixture.player_ptr->oldpy = 9;
    fixture.player_ptr->oldpx = 10;
    fixture.y = 10;
    fixture.x = 10;
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 2, 3);
    CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(2, 3));
    CHECK_EQ(fixture.player_ptr->oldpy, 9);
    CHECK_EQ(fixture.player_ptr->oldpx, 10);
    CHECK_EQ(fixture.floor_ptr->grid_array[2][3].m_idx, 0);
    apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 3, 4);
    CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(3, 4));
}

TEST_CASE("FixedMapPD town JSONC files select conditional rows and starts")
{
    FixedMapFixture fixture;
    test::ScopedReaderState reader_state;
    test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
    test::TerrainListTestAccess wall_tag(TerrainTag::GRANITE_WALL, 2);
    test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    const auto restore = test::scoped_restore(ANGBAND_DIR_EDIT, vanilla_town, lite_town, quit_aux);
    TownFiles files;
    write_application_town(files, make_application_town());
    ANGBAND_DIR_EDIT = files.directory;
    vanilla_town = lite_town = false;
    quit_aux = throw_town_load_failure;
    init_flags = INIT_CREATE_DUNGEON;
    const ScopedLevels scoped_levels(7, 7);
    REQUIRE_NOTHROW(load_town_map(fixture.player_ptr));
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 1);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].info, (CAVE_MARK | CAVE_GLOW));
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].special, 5);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][1].feat, 2);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][1].info, CAVE_ROOM);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][1].special, 17);
    CHECK_EQ(fixture.floor_ptr->grid_array[1][0].feat, 2);
    CHECK_EQ(fixture.floor_ptr->grid_array[1][1].feat, 1);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][2].feat, 0);
    CHECK_EQ(fixture.player_ptr->oldpy, 1);
    CHECK_EQ(fixture.player_ptr->oldpx, 1);
    CHECK_EQ(fixture.floor_ptr->height, SCREEN_HGT);
    CHECK_EQ(fixture.floor_ptr->width, SCREEN_WID);
    PlayerLevel::get_instance().assign_current(8);
    fixture.player_ptr->oldpy = fixture.player_ptr->oldpx = 0;
    REQUIRE_NOTHROW(load_town_map(fixture.player_ptr));
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 2);
    CHECK_EQ(fixture.floor_ptr->grid_array[1][1].feat, 2);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    CHECK_EQ(fixture.player_ptr->oldpx, 1);
}

TEST_CASE("FixedMapPD town JSONC honors only features and only buildings")
{
    FixedMapFixture fixture;
    test::ScopedReaderState reader_state;
    test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
    test::TerrainListTestAccess wall_tag(TerrainTag::GRANITE_WALL, 2);
    test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    const auto restore = test::scoped_restore(ANGBAND_DIR_EDIT, vanilla_town, lite_town, quit_aux);
    TownFiles files;
    write_application_town(files, make_application_town());
    ANGBAND_DIR_EDIT = files.directory;
    vanilla_town = lite_town = false;
    quit_aux = throw_town_load_failure;
    const ScopedLevels scoped_levels(7, 7);
    init_flags = INIT_ONLY_FEATURES;
    auto &grid = fixture.floor_ptr->grid_array[0][0];
    grid.info = CAVE_ROOM;
    grid.special = 19;
    REQUIRE_NOTHROW(load_town_map(fixture.player_ptr));
    CHECK_EQ(grid.feat, 1);
    CHECK_EQ(grid.info, CAVE_ROOM);
    CHECK_EQ(grid.special, 19);
    CHECK_EQ(fixture.floor_ptr->height, 0);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    CHECK_EQ(fixture.player_ptr->oldpx, 0);
    init_flags = static_cast<init_flags_type>(INIT_ONLY_BUILDINGS | INIT_CREATE_DUNGEON);
    std::filesystem::remove(files.directory / "TownPreferences.jsonc");
    grid.feat = 2;
    REQUIRE_NOTHROW(load_town_map(fixture.player_ptr));
    CHECK_EQ(grid.feat, 2);
    CHECK_EQ(grid.info, CAVE_ROOM);
    CHECK_EQ(grid.special, 19);
    CHECK_EQ(fixture.floor_ptr->height, 0);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    CHECK_EQ(fixture.player_ptr->oldpx, 0);
}

TEST_CASE("FixedMapPD town JSONC rejects ambiguous maps and missing selected starts")
{
    FixedMapFixture fixture;
    test::ScopedReaderState reader_state;
    test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
    test::TerrainListTestAccess wall_tag(TerrainTag::GRANITE_WALL, 2);
    test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    const auto restore = test::scoped_restore(ANGBAND_DIR_EDIT, vanilla_town, lite_town, quit_aux);
    TownFiles files;
    auto town = make_application_town();
    town["mapVariants"][1]["when"] = "[EQU $LEVEL 7]";
    write_application_town(files, town);
    ANGBAND_DIR_EDIT = files.directory;
    vanilla_town = lite_town = false;
    quit_aux = throw_town_load_failure;
    const ScopedLevels scoped_levels(7, 7);
    init_flags = INIT_CREATE_DUNGEON;
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 0);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    town["mapVariants"][0]["when"] = "[EQU $LEVEL 8]";
    town["mapVariants"][1]["when"] = "[EQU $LEVEL 8]";
    files.write("towns/fixture.jsonc", town);
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 0);
    CHECK_EQ(fixture.player_ptr->oldpx, 0);
}

/*!
 * @brief 町の共通凡例と町の定義の一覧の読み込みに失敗したら、町のマップを読まずに終了する
 * @details 町の外（町番号0）で一覧に無いときは、町のマップを読まずに成功する。町にいて一覧に無いときは、
 * 店の無い町が黙ってできないよう終了する。
 */
TEST_CASE("FixedMapPD town JSONC stops at invalid preference and definition list files")
{
    FixedMapFixture fixture;
    test::ScopedReaderState reader_state;
    test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
    test::TerrainListTestAccess wall_tag(TerrainTag::GRANITE_WALL, 2);
    test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    const auto restore = test::scoped_restore(ANGBAND_DIR_EDIT, vanilla_town, lite_town, quit_aux);
    TownFiles files;
    write_application_town(files, make_application_town());
    ANGBAND_DIR_EDIT = files.directory;
    vanilla_town = lite_town = false;
    quit_aux = throw_town_load_failure;
    const ScopedLevels scoped_levels(7, 7);
    init_flags = INIT_CREATE_DUNGEON;
    const auto &grid = fixture.floor_ptr->grid_array[0][0];

    files.write("TownPreferences.jsonc", { { "version", 2 } });
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    std::filesystem::remove(files.directory / "TownPreferences.jsonc");
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    CHECK_EQ(grid.feat, 0);

    write_application_town(files, make_application_town());
    files.write("TownDefinitionList.jsonc", { { "version", 1 }, { "towns", nlohmann::json::object() } });
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    std::filesystem::remove(files.directory / "TownDefinitionList.jsonc");
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    CHECK_EQ(grid.feat, 0);

    auto &world = AngbandWorld::get_instance();
    const auto previous_town_index = world.get_town_index();
    const auto restore_town_index = util::make_finalizer([&world, previous_town_index] { world.set_town_index(previous_town_index); });
    files.write("TownDefinitionList.jsonc", { { "version", 1 }, { "towns", { { "1", "towns/fixture.jsonc" } } } });
    world.set_town_index(0);
    REQUIRE_NOTHROW(load_town_map(fixture.player_ptr));
    CHECK_EQ(grid.feat, 0);
    CHECK_EQ(fixture.player_ptr->oldpy, 0);
    world.set_town_index(2);
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    CHECK_EQ(grid.feat, 0);
}

/*!
 * @brief 町のマップのファイルが無いときや、JSONC として読めないファイルがあるときは、町のマップを読まずに終了する
 */
TEST_CASE("FixedMapPD town JSONC stops at a missing town map and unparsable files")
{
    FixedMapFixture fixture;
    test::ScopedReaderState reader_state;
    test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
    test::TerrainListTestAccess wall_tag(TerrainTag::GRANITE_WALL, 2);
    test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    const auto restore = test::scoped_restore(ANGBAND_DIR_EDIT, vanilla_town, lite_town, quit_aux);
    TownFiles files;
    write_application_town(files, make_application_town());
    ANGBAND_DIR_EDIT = files.directory;
    vanilla_town = lite_town = false;
    quit_aux = throw_town_load_failure;
    const ScopedLevels scoped_levels(7, 7);
    init_flags = INIT_CREATE_DUNGEON;
    const auto &grid = fixture.floor_ptr->grid_array[0][0];

    std::filesystem::remove(files.directory / "towns/fixture.jsonc");
    CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
    CHECK_EQ(grid.feat, 0);

    for (const auto *name : { "TownPreferences.jsonc", "TownDefinitionList.jsonc", "towns/fixture.jsonc" }) {
        CAPTURE(name);
        write_application_town(files, make_application_town());
        files.write_raw(name, "{ \"version\": 1,");
        CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
        CHECK_EQ(grid.feat, 0);
    }
}

TEST_CASE("FixedMapPD quest start deletes an occupying monster and decrements its population")
{
    FixedMapFixture fixture;
    auto &monraces = MonraceList::get_instance();
    const MonraceList::Container previous_monraces(monraces.begin(), monraces.end());
    {
        test::FixedMapMonraceTestAccess monrace_state;
        const auto monrace_id = static_cast<MonraceId>(1);
        monraces.emplace(monrace_id);
        MonracePopulations::get_instance().get_population(monrace_id).set_current_number(1);
        MONSTER_IDX index = 1;
        while (index == Target::get_last_target().get_m_idx() || HealthBarTracker::get_instance().is_tracking(index)) {
            ++index;
        }
        auto &monster = fixture.floor_ptr->m_list[index];
        monster.r_idx = monster.ap_r_idx = monrace_id;
        monster.set_position(Pos2D(2, 3));
        fixture.floor_ptr->grid_array[2][3].m_idx = index;
        fixture.floor_ptr->m_cnt = 1;
        fixture.floor_ptr->m_max = index + 1;
        fixture.floor_ptr->quest_number = static_cast<QuestId>(1);
        fixture.y = fixture.x = 10;
        init_flags = INIT_CREATE_DUNGEON;
        REQUIRE_UNARY(monster.is_valid());
        apply_fixed_map_start(fixture.player_ptr, &fixture.generator, 2, 3);
        CHECK_EQ(fixture.player_ptr->get_position(), Pos2D(2, 3));
        CHECK_EQ(fixture.floor_ptr->grid_array[2][3].m_idx, 0);
        CHECK_UNARY_FALSE(monster.is_valid());
        CHECK_EQ(fixture.floor_ptr->m_cnt, 0);
        CHECK_EQ(MonracePopulations::get_instance().get_population(monrace_id).get_current_number(), 0);
    }
    REQUIRE_EQ(monraces.size(), previous_monraces.size());
    for (const auto &[id, previous] : previous_monraces) {
        CHECK_EQ(monraces.get_monrace_shared(id), previous);
    }
}

TEST_CASE("FixedMapPD monrace fixture restores shared definition identity")
{
    test::FixedMapMonraceTestAccess original_state;
    auto &monraces = MonraceList::get_instance();
    const auto original_id = static_cast<MonraceId>(1);
    monraces.emplace(original_id);
    MonracePopulations::get_instance().get_population(original_id).set_current_number(9);
    const auto original = monraces.get_monrace_shared(original_id);
    {
        test::FixedMapMonraceTestAccess temporary_state;
        CHECK_UNARY(monraces.empty());
        monraces.emplace(static_cast<MonraceId>(2));
        MonracePopulations::get_instance().get_population(static_cast<MonraceId>(2)).set_current_number(1);
    }
    REQUIRE_EQ(monraces.size(), 1);
    CHECK_EQ(monraces.get_monrace_shared(original_id), original);
    CHECK_EQ(MonracePopulations::get_instance().get_population(original_id).get_current_number(), 9);
    auto &configs = MonraceConfigs::get_instance();
    CHECK_UNARY(configs.contains(original_id));
    CHECK_UNARY_FALSE(configs.contains(static_cast<MonraceId>(2)));
    auto &populations = MonracePopulations::get_instance();
    CHECK_UNARY(populations.contains(original_id));
    CHECK_UNARY_FALSE(populations.contains(static_cast<MonraceId>(2)));
}

TEST_CASE("FixedMapPD validates all town ego rules before applying letters")
{
    const test::LegendEgoFixture ego_state;
    FixedMapFixture fixture;
    const test::ScopedReaderState reader_state;
    const test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
    const test::TerrainListTestAccess wall_tag(TerrainTag::GRANITE_WALL, 2);
    const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    const auto restore = test::scoped_restore(ANGBAND_DIR_EDIT, vanilla_town, lite_town, quit_aux);
    vanilla_town = lite_town = false;
    quit_aux = throw_town_load_failure;
    const ScopedLevels scoped_levels(7, 7);
    for (const auto *text : {
             R"({"object":42,"ego":1})",
             R"({"object":42,"ego":102})",
             R"({"object":94,"ego":33})",
             R"({"object":42,"ego":65,"trap":"GRANITE"})",
             R"({"object":42,"ego":65,"trap":{"random":true}})",
             R"({"object":{"questReward":true},"ego":65})" }) {
        const auto cell = nlohmann::json::parse(text);
        for (const bool only_buildings : { false, true }) {
            for (const bool preferences : { false, true }) {
                CAPTURE(text);
                CAPTURE(only_buildings);
                CAPTURE(preferences);
                TownFiles files;
                ANGBAND_DIR_EDIT = files.directory;
                auto town = make_application_town();
                if (!preferences) {
                    town["featureRules"][0]["when"] = "[EQU $LEVEL 999]";
                    town["featureRules"][0]["definition"] = cell;
                    TownMapDefinition output;
                    output.features.emplace_back();
                    output.features.front().symbol = '?';
                    CHECK_EQ(test::to_error_code(TownMapReader(town).read(output, 66, 198, only_buildings)), ParseErrorType::INVALID_VALUE);
                    REQUIRE_EQ(output.features.size(), 1);
                    CHECK_EQ(output.features.front().symbol, '?');
                }
                write_application_town(files, town);
                if (preferences) {
                    auto pref_cell = cell;
                    pref_cell["terrain"] = "FLOOR";
                    pref_cell["caveInfo"] = nlohmann::json::array();
                    const nlohmann::json pref = { { "version", 1 }, { "legend", { { "A", pref_cell } } } };
                    TownPreferencesLegend output{ { '?', dungeon_grid{} } };
                    CHECK_EQ(test::to_error_code(TownPreferencesReader(pref).read(output, parse_quest_legend_cell)), ParseErrorType::INVALID_VALUE);
                    REQUIRE_EQ(output.size(), 1);
                    CHECK_EQ(output.front().first, '?');
                    files.write("TownPreferences.jsonc", pref);
                }
                // 建物専用モードでは町共通凡例を読まないため、読込失敗の検査から除外する。
                if (preferences && only_buildings) {
                    continue;
                }
                init_flags = only_buildings ? INIT_ONLY_BUILDINGS : INIT_CREATE_DUNGEON;
                const auto old_a = letter['A'];
                const auto old_b = letter['B'];
                CHECK_THROWS_AS(load_town_map(fixture.player_ptr), TownMapLoadFailure);
                CHECK_EQ(letter['A'].feature, old_a.feature);
                CHECK_EQ(letter['A'].object, old_a.object);
                CHECK_EQ(letter['B'].feature, old_b.feature);
                CHECK_EQ(letter['B'].ego, old_b.ego);
                CHECK_EQ(fixture.floor_ptr->grid_array[0][0].feat, 0);
            }
        }
    }
}

TEST_CASE("QuestFixedMap generates specified and random egos")
{
    const test::LegendEgoFixture ego_state;
    for (const bool random : { false, true }) {
        FixedMapFixture fixture;
        const auto restore = scoped_quest_layout_state();
        const auto rng = test::scoped_rng(12345);
        const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
        const test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
        fixture.floor_ptr->o_list.resize(1);
        QuestType quest;
        QuestFixedMap map;
        auto data = nlohmann::json::parse(R"({"terrain":"FLOOR","object":42,"ego":65})");
        if (random) {
            data["ego"] = { { "random", true } };
        }
        REQUIRE_UNARY(parse_quest_legend_cell(data, map.legend['!']).has_value());
        map.maps = { { "!" } };
        fixture.floor_ptr->quest_number = QuestId::THIEF;
        init_flags = INIT_CREATE_DUNGEON;
        REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
        REQUIRE_EQ(fixture.floor_ptr->o_list.size(), 2);
        const auto &item = *fixture.floor_ptr->o_list[1];
        CHECK_EQ(item.bi_id, 42);
        CHECK_UNARY(item.is_ego());
        CHECK_UNARY_FALSE(item.is_random_artifact());
        if (random) {
            CHECK_UNARY(can_apply_ego(item.bi_key, item.ego_idx));
        } else {
            CHECK_EQ(item.ego_idx, EgoType::DF);
        }
    }
}

TEST_CASE("QuestFixedMap without ego preserves magic and subsequent RNG")
{
    const test::LegendEgoFixture ego_state;
    FixedMapFixture fixture;
    const auto restore = scoped_quest_layout_state();
    fixture.floor_ptr->o_list.resize(1);
    fixture.floor_ptr->base_level = 40;
    ItemEntity expected;
    uint32_t expected_next{};
    {
        const auto rng = test::scoped_rng(12345);
        expected = ItemEntity(42);
        ItemMagicApplier(fixture.player_ptr, &expected, fixture.floor_ptr->base_level, AM_NO_FIXED_ART | AM_GOOD).execute();
        expected_next = get_game_rng()();
    }
    const auto rng = test::scoped_rng(12345);
    QuestType quest;
    QuestFixedMap map;
    map.legend['!'].grid.feature = 1;
    map.legend['!'].grid.object = 42;
    map.maps = { { "!" } };
    fixture.floor_ptr->quest_number = QuestId::THIEF;
    init_flags = INIT_CREATE_DUNGEON;
    REQUIRE_UNARY(generate_quest_floor_from_json(fixture.player_ptr, quest, map).has_value());
    REQUIRE_EQ(fixture.floor_ptr->o_list.size(), 2);
    const auto &actual = *fixture.floor_ptr->o_list[1];
    CHECK_EQ(actual.bi_id, expected.bi_id);
    CHECK_EQ(actual.ego_idx, expected.ego_idx);
    CHECK_EQ(actual.to_h, expected.to_h);
    CHECK_EQ(actual.to_d, expected.to_d);
    CHECK_EQ(actual.to_a, expected.to_a);
    CHECK_EQ(actual.pval, expected.pval);
    CHECK_EQ(actual.damage_dice.num, expected.damage_dice.num);
    CHECK_EQ(actual.damage_dice.sides, expected.damage_dice.sides);
    CHECK_EQ(actual.art_flags.str(), expected.art_flags.str());
    CHECK_EQ(actual.is_random_artifact(), expected.is_random_artifact());
    CHECK_EQ(get_game_rng()(), expected_next);
}

TEST_CASE("FixedMapPD town JSONC generates specified and random egos")
{
    const test::LegendEgoFixture ego_state;
    for (const bool random : { false, true }) {
        FixedMapFixture fixture;
        const auto rng = test::scoped_rng(12345);
        const test::ScopedReaderState reader_state;
        const test::TerrainListTestAccess floor_tag(TerrainTag::FLOOR, 1);
        const test::TerrainListTestAccess wall_tag(TerrainTag::GRANITE_WALL, 2);
        const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
        const auto restore = test::scoped_restore(ANGBAND_DIR_EDIT, vanilla_town, lite_town, quit_aux);
        fixture.floor_ptr->o_list.resize(1);
        TownFiles files;
        auto town = make_application_town();
        town["mapVariants"] = { { { "rows", { "B" } } } };
        town["startingPositions"] = { { { "y", 0 }, { "x", 0 } } };
        auto &cell = town["featureRules"][0]["definition"];
        cell["object"] = 42;
        cell["ego"] = 65;
        if (random) {
            cell["ego"] = { { "random", true } };
        }
        write_application_town(files, town);
        ANGBAND_DIR_EDIT = files.directory;
        vanilla_town = lite_town = false;
        quit_aux = throw_town_load_failure;
        const ScopedLevels scoped_levels(7, 7);
        init_flags = INIT_CREATE_DUNGEON;
        REQUIRE_NOTHROW(load_town_map(fixture.player_ptr));
        REQUIRE_EQ(fixture.floor_ptr->o_list.size(), 2);
        const auto &item = *fixture.floor_ptr->o_list[1];
        CHECK_EQ(item.bi_id, 42);
        CHECK_UNARY(item.is_ego());
        CHECK_UNARY_FALSE(item.is_random_artifact());
        if (random) {
            CHECK_UNARY(can_apply_ego(item.bi_key, item.ego_idx));
        } else {
            CHECK_EQ(item.ego_idx, EgoType::DF);
        }
    }
}
