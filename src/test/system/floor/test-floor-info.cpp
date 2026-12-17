/*!
 * @file test-floor-info.cpp
 * @brief FloorType のテスト
 */

#include "monster/monster-timed-effects.h"
#include "system/deferred-update-requests.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "test/scoped-redrawing-flags.h"
#include "test/system/monrace-list-test-access.h"
#include "util/finalizer.h"
#include <algorithm>
#include <doctest/doctest.h>
#include <initializer_list>
#include <memory>
#include <set>

TEST_CASE("Walls between the old and new player rows and columns are redrawn")
{
    auto &terrains = TerrainList::get_instance();
    const auto old_size = terrains.size();
    const auto restore = util::make_finalizer([&terrains, old_size] { terrains.resize(old_size); });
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

    auto floor_unique = std::make_unique<FloorType>();
    auto *const floor_ptr = floor_unique.get();
    floor_ptr->width = 9;
    floor_ptr->height = 9;
    for (const auto &pos : floor_ptr->get_area()) {
        floor_ptr->get_grid(pos).feat = floor_id;
    }

    const auto check_marked = [&](const Pos2D &p_pos_old, const Pos2D &p_pos_new, std::initializer_list<Pos2D> walls_in_view, std::initializer_list<Pos2D> expected) {
        for (const auto &pos : walls_in_view) {
            floor_ptr->get_grid(pos).feat = wall_id;
            floor_ptr->set_view_at(pos);
        }

        floor_ptr->set_note_and_redraw_walls_lit_from_player_side(p_pos_old, p_pos_new);
        const auto points = floor_ptr->collect_redraw_points();
        CHECK_EQ(points.size(), expected.size());
        for (const auto &pos : walls_in_view) {
            const auto is_expected = std::find(expected.begin(), expected.end(), pos) != expected.end();
            CHECK_EQ(((floor_ptr->get_grid(pos).info & CAVE_NOTE) != 0), is_expected);
            CHECK_EQ((std::find(points.begin(), points.end(), pos) != points.end()), is_expected);
        }
    };

    SUBCASE("A step marks walls on the old and new rows and columns")
    {
        const Pos2D wall_on_row{ 4, 7 };
        const Pos2D wall_on_old_column{ 1, 3 };
        const Pos2D wall_on_new_column{ 7, 4 };
        const Pos2D wall_off_lines{ 1, 1 };
        check_marked({ 4, 3 }, { 4, 4 }, { wall_on_row, wall_on_old_column, wall_on_new_column, wall_off_lines }, { wall_on_row, wall_on_old_column, wall_on_new_column });
    }

    SUBCASE("A long move also marks walls on the rows and columns in between")
    {
        const Pos2D wall_on_middle_row{ 3, 7 };
        const Pos2D wall_on_middle_column{ 7, 3 };
        const Pos2D wall_off_lines{ 7, 7 };
        check_marked({ 1, 1 }, { 5, 5 }, { wall_on_middle_row, wall_on_middle_column, wall_off_lines }, { wall_on_middle_row, wall_on_middle_column });
    }

    SUBCASE("Floors and walls out of view are not marked")
    {
        const Pos2D floor_on_row{ 4, 1 };
        floor_ptr->set_view_at(floor_on_row);
        floor_ptr->get_grid({ 7, 3 }).feat = wall_id;
        check_marked({ 4, 3 }, { 4, 4 }, {}, {});
        CHECK_EQ((floor_ptr->get_grid(floor_on_row).info & CAVE_NOTE), 0);
        CHECK_EQ((floor_ptr->get_grid({ 7, 3 }).info & CAVE_NOTE), 0);
    }
}

TEST_CASE("Monster indices with a positive timed effect are collected in ascending order")
{
    auto floor_unique = std::make_unique<FloorType>();
    auto *const floor_ptr = floor_unique.get();

    SUBCASE("Living monsters are returned in index order")
    {
        floor_ptr->m_max = 6;
        for (short i = 1; i < floor_ptr->m_max; i++) {
            floor_ptr->m_list[i].r_idx = MonraceId::FILTHY_URCHIN;
        }

        // 0番は空き番なので、効果があっても含めない
        floor_ptr->m_list[0].r_idx = MonraceId::FILTHY_URCHIN;
        floor_ptr->m_list[0].set_timed_effect(MonsterTimedEffect::SLEEP, 10);
        // 無効な種族は含めない
        floor_ptr->m_list[2].r_idx = MonraceId::PLAYER;
        floor_ptr->m_list[4].set_timed_effect(MonsterTimedEffect::SLEEP, 10);
        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 10);
        floor_ptr->m_list[2].set_timed_effect(MonsterTimedEffect::SLEEP, 10);
        floor_ptr->m_list[3].set_timed_effect(MonsterTimedEffect::SLEEP, 0);
        floor_ptr->m_list[5].set_timed_effect(MonsterTimedEffect::STUN, 3);

        CHECK_EQ(floor_ptr->collect_monster_indices(MonsterTimedEffect::SLEEP), std::set<short>{ 1, 4 });
        CHECK_EQ(floor_ptr->collect_monster_indices(MonsterTimedEffect::STUN), std::set<short>{ 5 });
        CHECK_UNARY(floor_ptr->collect_monster_indices(MonsterTimedEffect::FAST).empty());
    }
}

TEST_CASE("collect_monster_indices follows the current timed effect")
{
    auto floor_unique = std::make_unique<FloorType>();
    auto *const floor_ptr = floor_unique.get();
    const auto collected = [&floor_ptr](MonsterTimedEffect mte) {
        return floor_ptr->collect_monster_indices(mte);
    };

    SUBCASE("A duration of one is included and a negative duration is excluded")
    {
        floor_ptr->m_max = 4;
        for (short i = 1; i < floor_ptr->m_max; i++) {
            floor_ptr->m_list[i].r_idx = MonraceId::FILTHY_URCHIN;
        }

        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 1);
        floor_ptr->m_list[2].set_timed_effect(MonsterTimedEffect::SLEEP, -1);
        floor_ptr->m_list[3].set_timed_effect(MonsterTimedEffect::SLEEP, 0);
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{ 1 });
    }

    SUBCASE("Indices at or above m_max are excluded")
    {
        floor_ptr->m_max = 3;
        for (short i = 1; i <= 4; i++) {
            floor_ptr->m_list[i].r_idx = MonraceId::FILTHY_URCHIN;
            floor_ptr->m_list[i].set_timed_effect(MonsterTimedEffect::SLEEP, 5);
        }

        // m_max 以上に効果が残っていても、今のフロアのモンスターではない
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{ 1, 2 });
        floor_ptr->m_max = 2;
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{ 1 });
    }

    SUBCASE("Effects on the same monster are collected separately")
    {
        floor_ptr->m_max = 3;
        floor_ptr->m_list[1].r_idx = MonraceId::FILTHY_URCHIN;
        floor_ptr->m_list[2].r_idx = MonraceId::FILTHY_URCHIN;
        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 4);
        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::FAST, 2);
        floor_ptr->m_list[2].set_timed_effect(MonsterTimedEffect::FEAR, 1);

        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{ 1 });
        CHECK_EQ(collected(MonsterTimedEffect::FAST), std::set<short>{ 1 });
        CHECK_EQ(collected(MonsterTimedEffect::FEAR), std::set<short>{ 2 });
        CHECK_EQ(collected(MonsterTimedEffect::STUN), std::set<short>{});
    }

    SUBCASE("Updating a duration changes the next result")
    {
        floor_ptr->m_max = 2;
        floor_ptr->m_list[1].r_idx = MonraceId::FILTHY_URCHIN;
        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 5);
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{ 1 });

        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 0);
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{});

        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 2);
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{ 1 });
    }

    SUBCASE("Editing the returned set does not change the monsters")
    {
        floor_ptr->m_max = 2;
        floor_ptr->m_list[1].r_idx = MonraceId::FILTHY_URCHIN;
        floor_ptr->m_list[1].set_timed_effect(MonsterTimedEffect::SLEEP, 5);
        auto indices = floor_ptr->collect_monster_indices(MonsterTimedEffect::SLEEP);
        indices.insert(99);
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), std::set<short>{ 1 });
    }
}

TEST_CASE("Timed effect maxima match the effect range")
{
    auto expected = MONSTER_TIMED_EFFECT_RANGE.begin();
    for (const auto &[effect, max_turns] : MONSTER_TIMED_EFFECT_MAX_TURNS) {
        CAPTURE(effect);
        CAPTURE(max_turns);
        REQUIRE_NE(expected, MONSTER_TIMED_EFFECT_RANGE.end());
        CHECK_EQ(effect, *expected);
        CHECK_GT(max_turns, 0);
        ++expected;
    }

    CHECK_EQ(expected, MONSTER_TIMED_EFFECT_RANGE.end());
}

TEST_CASE("FloorType::set_monster_timed_effect stores the duration on the monster")
{
    const auto restore_flags = test::scoped_restore_redrawing_flags<StatusRecalculatingFlag>();
    // 睡眠の変化は種族の光源フラグを見るので、空の定義を用意する
    test::MonraceListTestAccess monraces_guard;
    MonraceList::get_instance().emplace(MonraceId::FILTHY_URCHIN);
    auto floor_unique = std::make_unique<FloorType>();
    auto *const floor_ptr = floor_unique.get();
    floor_ptr->m_max = 2;
    floor_ptr->m_list[1].r_idx = MonraceId::FILTHY_URCHIN;
    const std::set<short> index_one{ 1 };
    const auto collected = [&floor_ptr](MonsterTimedEffect mte) {
        return floor_ptr->collect_monster_indices(mte);
    };

    SUBCASE("Each effect is clamped to its own maximum and only a change is reported")
    {
        for (const auto &[effect, max_turns] : MONSTER_TIMED_EFFECT_MAX_TURNS) {
            CAPTURE(effect);
            CAPTURE(max_turns);
            CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, effect, max_turns + 1));
            CHECK_EQ(floor_ptr->m_list[1].get_timed_effect(effect), static_cast<short>(max_turns));
            CHECK_EQ(collected(effect), index_one);
            CHECK_UNARY_FALSE(floor_ptr->set_monster_timed_effect(1, effect, max_turns + 50));
            CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, effect, -1));
            CHECK_EQ(floor_ptr->m_list[1].get_timed_effect(effect), 0);
            CHECK_UNARY_FALSE(floor_ptr->set_monster_timed_effect(1, effect, -1));
            CHECK_EQ(collected(effect), std::set<short>{});
        }

        CHECK_EQ(floor_ptr->m_list[1].energy_need, 0);
    }

    SUBCASE("Each effect changes only its own duration")
    {
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::SLEEP, 10));
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::FAST, 11));
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::SLOW, 12));
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::STUN, 13));
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::CONFUSION, 14));
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::FEAR, 15));
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::INVULNERABILITY, 16, false));

        const auto &monster = floor_ptr->m_list[1];
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLEEP), 10);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::FAST), 11);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::SLOW), 12);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::STUN), 13);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::CONFUSION), 14);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::FEAR), 15);
        CHECK_EQ(monster.get_timed_effect(MonsterTimedEffect::INVULNERABILITY), 16);
        CHECK_EQ(monster.energy_need, 0);
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), index_one);
        CHECK_EQ(collected(MonsterTimedEffect::FAST), index_one);
        CHECK_EQ(collected(MonsterTimedEffect::SLOW), index_one);
        CHECK_EQ(collected(MonsterTimedEffect::STUN), index_one);
        CHECK_EQ(collected(MonsterTimedEffect::CONFUSION), index_one);
        CHECK_EQ(collected(MonsterTimedEffect::FEAR), index_one);
        CHECK_EQ(collected(MonsterTimedEffect::INVULNERABILITY), index_one);
    }

    SUBCASE("Clearing one effect leaves the others")
    {
        floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::SLEEP, 10);
        floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::FAST, 11);
        floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::STUN, 13);
        CHECK_UNARY(floor_ptr->set_monster_timed_effect(1, MonsterTimedEffect::FAST, 0));

        CHECK_EQ(floor_ptr->m_list[1].get_timed_effect(MonsterTimedEffect::SLEEP), 10);
        CHECK_EQ(floor_ptr->m_list[1].get_timed_effect(MonsterTimedEffect::FAST), 0);
        CHECK_EQ(floor_ptr->m_list[1].get_timed_effect(MonsterTimedEffect::STUN), 13);
        CHECK_EQ(collected(MonsterTimedEffect::SLEEP), index_one);
        CHECK_EQ(collected(MonsterTimedEffect::FAST), std::set<short>{});
        CHECK_EQ(collected(MonsterTimedEffect::STUN), index_one);
    }
}
