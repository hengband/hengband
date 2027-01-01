/*!
 * @file test-player-view.cpp
 * @brief プレイヤーがマスとモンスターを見ているかの判定のテスト
 */

#include "player/player-view.h"

#include "game-option/text-display-options.h"
#include "system/angband-system.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "test/scoped-restore.h"
#include "timed-effect/timed-effects.h"
#include "util/finalizer.h"

#include <doctest/doctest.h>

#include <array>
#include <memory>

namespace {

struct SightFixture {
    SightFixture()
    {
        auto &terrains = TerrainList::get_instance();
        const auto floor_index = terrains.size();
        terrains.resize(floor_index + 2);
        this->floor_id = static_cast<short>(floor_index);
        this->wall_id = static_cast<short>(floor_index + 1);
        auto &plain = terrains.get_terrain(this->floor_id);
        plain.idx = this->floor_id;
        plain.mimic = this->floor_id;
        plain.flags.clear();
        plain.flags.set(TerrainCharacteristics::FLOOR).set(TerrainCharacteristics::LOS).set(TerrainCharacteristics::PROJECTION);
        auto &wall = terrains.get_terrain(this->wall_id);
        wall.idx = this->wall_id;
        wall.mimic = this->wall_id;
        wall.flags.clear();
        wall.flags.set(TerrainCharacteristics::WALL);

        this->floor().width = 5;
        this->floor().height = 5;
        this->player().current_floor_ptr = &this->floor();
        this->player().set_position({ 2, 2 });
        this->fill(this->floor_id);
    }

    SightFixture(const SightFixture &) = delete;
    SightFixture &operator=(const SightFixture &) = delete;
    SightFixture(SightFixture &&) = default;
    SightFixture &operator=(SightFixture &&) = default;

    FloorType &floor()
    {
        return *this->floor_unique;
    }

    PlayerType &player()
    {
        return *this->player_unique;
    }

    void fill(short terrain_id)
    {
        for (auto y = 0; y < this->floor().height; ++y) {
            for (auto x = 0; x < this->floor().width; ++x) {
                auto &grid = this->floor().get_grid({ y, x });
                grid.feat = terrain_id;
                grid.mimic = 0;
                grid.info = 0;
            }
        }
    }

    std::unique_ptr<FloorType> floor_unique = std::make_unique<FloorType>();
    std::unique_ptr<PlayerType> player_unique = std::make_unique<PlayerType>();
    short floor_id = 0;
    short wall_id = 0;
};

}

TEST_CASE("player_can_see_bold follows blindness, light, and line of sight")
{
    auto &system = AngbandSystem::get_instance();
    const auto restore_phase = util::make_finalizer([was_phase_out = system.is_phase_out(), &system] {
        system.set_phase_out(was_phase_out);
    });
    system.set_phase_out(false);
    auto &terrains = TerrainList::get_instance();
    const auto old_size = terrains.size();
    const auto restore_terrains = util::make_finalizer([&terrains, old_size] {
        terrains.resize(old_size);
    });
    SightFixture sight;
    auto &player = sight.player();
    auto &grid = sight.floor().get_grid({ 2, 2 });

    SUBCASE("Blindness hides a lit grid")
    {
        player.effects()->blindness().set(1);
        grid.info = CAVE_LITE;
        CHECK_UNARY_FALSE(player_can_see_bold(&player, { 2, 2 }));
    }

    SUBCASE("Torch light and monster light are visible")
    {
        grid.info = CAVE_LITE;
        CHECK_UNARY(player_can_see_bold(&player, { 2, 2 }));
        grid.info = CAVE_MNLT;
        CHECK_UNARY(player_can_see_bold(&player, { 2, 2 }));
    }

    SUBCASE("A grid outside the view and without light is invisible")
    {
        grid.info = 0;
        CHECK_UNARY_FALSE(player_can_see_bold(&player, { 2, 2 }));
    }

    SUBCASE("Noctovision sees a grid inside the view")
    {
        player.see_nocto = true;
        grid.info = CAVE_VIEW;
        CHECK_UNARY(player_can_see_bold(&player, { 2, 2 }));
    }

    SUBCASE("A viewed grid without permanent light is invisible")
    {
        grid.info = CAVE_VIEW;
        CHECK_UNARY_FALSE(player_can_see_bold(&player, { 2, 2 }));
    }

    SUBCASE("A glowing floor inside the view is visible")
    {
        grid.info = CAVE_VIEW | CAVE_GLOW;
        CHECK_UNARY(player_can_see_bold(&player, { 2, 2 }));
    }

    SUBCASE("A glowing wall is visible only from an illuminated floor beside the player")
    {
        const Pos2D wall_pos{ 2, 3 };
        sight.fill(sight.wall_id);
        auto &beside = sight.floor().get_grid({ 2, 2 });
        beside.feat = sight.floor_id;
        beside.info = CAVE_GLOW;
        auto &wall = sight.floor().get_grid(wall_pos);
        wall.info = CAVE_VIEW | CAVE_GLOW;
        CHECK_UNARY(player_can_see_bold(&player, wall_pos));

        beside.info = 0;
        CHECK_UNARY_FALSE(player_can_see_bold(&player, wall_pos));
    }

    SUBCASE("Monster darkness hides a glowing viewed grid")
    {
        grid.info = CAVE_VIEW | CAVE_GLOW | CAVE_MNDK;
        CHECK_UNARY_FALSE(player_can_see_bold(&player, { 2, 2 }));
    }

    SUBCASE("A diagonal wall is lit by any of the three cells on the player's side")
    {
        const Pos2D wall_pos{ 3, 3 };
        sight.fill(sight.wall_id);
        auto &wall = sight.floor().get_grid(wall_pos);
        wall.info = CAVE_VIEW | CAVE_GLOW;
        const std::array<Pos2D, 3> side_cells{ { { 2, 2 }, { 3, 2 }, { 2, 3 } } };
        for (const auto &side : side_cells) {
            for (const auto &other : side_cells) {
                auto &cell = sight.floor().get_grid(other);
                cell.feat = sight.wall_id;
                cell.info = 0;
            }

            auto &lit = sight.floor().get_grid(side);
            lit.feat = sight.floor_id;
            lit.info = CAVE_GLOW;
            CHECK_UNARY(player_can_see_bold(&player, wall_pos));
        }

        for (const auto &side : side_cells) {
            auto &cell = sight.floor().get_grid(side);
            cell.feat = sight.wall_id;
            cell.info = 0;
        }

        CHECK_UNARY_FALSE(player_can_see_bold(&player, wall_pos));
    }
}

TEST_CASE("is_seen requires a visible monster and a reason to count the view")
{
    auto &system = AngbandSystem::get_instance();
    const auto restore_phase = util::make_finalizer([was_phase_out = system.is_phase_out(), &system] {
        system.set_phase_out(was_phase_out);
    });
    system.set_phase_out(false);
    const auto restore_option = test::scoped_restore(ignore_unview);
    auto &terrains = TerrainList::get_instance();
    const auto old_size = terrains.size();
    const auto restore_terrains = util::make_finalizer([&terrains, old_size] {
        terrains.resize(old_size);
    });
    SightFixture sight;
    auto &player = sight.player();
    player.effects()->blindness().set(1);
    MonsterEntity monster;
    monster.ml = true;
    monster.set_position({ 2, 3 });

    SUBCASE("An unmarked monster is not seen")
    {
        monster.ml = false;
        ignore_unview = false;
        CHECK_UNARY_FALSE(is_seen(&player, monster));
    }

    SUBCASE("A marked monster is seen when out-of-view actions are shown")
    {
        ignore_unview = false;
        CHECK_UNARY(is_seen(&player, monster));
    }

    SUBCASE("Ignoring out-of-view actions hides a monster the player cannot see")
    {
        ignore_unview = true;
        CHECK_UNARY_FALSE(is_seen(&player, monster));
    }

    SUBCASE("Phase out shows a marked monster")
    {
        ignore_unview = true;
        system.set_phase_out(true);
        CHECK_UNARY(is_seen(&player, monster));
    }

    SUBCASE("A visible grid with a clear shot shows the monster")
    {
        ignore_unview = true;
        player.effects()->blindness().reset();
        auto &grid = sight.floor().get_grid(monster.get_position());
        grid.info = CAVE_LITE;
        CHECK_UNARY(is_seen(&player, monster));
    }
}
