/*!
 * @file test-monster-lore-snapshot.cpp
 * @brief 思い出の表示を決める値の写しのテスト
 */

#include "game-option/cheat-options.h"
#include "game-option/text-display-options.h"
#include "lore/monster-lore-snapshot.h"
#include "system/gamevalue.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "system/player-type-definition.h"
#include "test/scoped-restore.h"
#include "test/system/monrace-list-test-access.h"
#include "test/system/monrace-records-test-access.h"
#include "world/world.h"
#include <doctest/doctest.h>
#include <functional>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

TEST_CASE("MonsterLoreSnapshot compares the values shown in the monster recall")
{
    test::MonraceRecordsTestAccess records;
    test::MonraceListTestAccess monraces_access;
    auto &monraces = MonraceList::get_instance();
    monraces.emplace(static_cast<MonraceId>(1)).idx = static_cast<MonraceId>(1);
    monraces.emplace(static_cast<MonraceId>(2)).idx = static_cast<MonraceId>(2);
    const auto restore_options = test::scoped_restore(cheat_know);
    cheat_know = false;
    auto player_unique = std::make_unique<PlayerType>();
    auto &player = *player_unique;
    player.lev = 10;
    player.chp = 100;
    MonraceDefinition monrace;
    monrace.idx = static_cast<MonraceId>(1);
    const MonsterLoreSnapshot snapshot(player, monrace);
    CHECK_EQ(snapshot, MonsterLoreSnapshot(player, monrace));

    SUBCASE("Each lore value is compared")
    {
        // 初期化子の写し間違いに気づけるよう、値を 1 つずつ変えて比べる
        MonraceDefinition other_race;
        other_race.idx = static_cast<MonraceId>(2);
        CHECK_NE(snapshot, MonsterLoreSnapshot(player, other_race));

        auto &kill_record = MonraceRecords::get_instance().get_record(monrace.idx);
        const std::vector<std::pair<std::string_view, std::function<void()>>> kill_changes{
            { "killed_player_count", [&] { kill_record.set_killed_player_count(1); } },
            { "witnessed_kills_this_game", [&] { kill_record.set_witnessed_kills_this_game(1); } },
            { "kills_this_game", [&] { kill_record.set_kills_this_game(1); } },
            { "kills_all_games", [&] { kill_record.set_kills_all_games(1); } },
        };
        for (const auto &[name, change] : kill_changes) {
            CAPTURE(name);
            change();
            CHECK_NE(snapshot, MonsterLoreSnapshot(player, monrace));
            kill_record.set_killed_player_count(0);
            kill_record.set_witnessed_kills_this_game(0);
            kill_record.set_kills_this_game(0);
            kill_record.set_kills_all_games(0);
        }

        const std::vector<std::pair<std::string_view, std::function<void()>>> observation_changes{
            { "woken_count", [&] { kill_record.increment_woken_count(); } },
            { "unnoticed_count", [&] { kill_record.increment_unnoticed_count(); } },
            { "knows_evolution", [&] { kill_record.notice_evolution(); } },
            { "most_gold_dropped", [&] { kill_record.set_most_gold_dropped(1); } },
            { "most_items_dropped", [&] { kill_record.set_most_items_dropped(1); } },
            { "seen_spell_kinds_count", [&] { kill_record.increment_seen_spell_kinds_count(); } },
            { "seen_blows_count", [&] { kill_record.increment_seen_blows_count(MAX_NUM_BLOWS - 1); } },
            { "known_abilities", [&] { kill_record.learn_ability(MonsterAbilityType::SHRIEK); } },
            { "known_auras", [&] { kill_record.learn_aura(MonsterAuraType::FIRE); } },
            { "known_habits", [&] { kill_record.learn_habit(MonsterBehaviorType::NEVER_MOVE); } },
            { "known_resistances", [&] { kill_record.learn_resistance(MonsterResistanceType::RESIST_FIRE); } },
            { "known_drops", [&] { kill_record.learn_drop(MonsterDropType::DROP_GOOD); } },
            { "known_movements", [&] { kill_record.learn_movement(MonsterFeatureType::CAN_FLY); } },
            { "known_special_traits", [&] { kill_record.learn_special_trait(MonsterSpecialType::DIMINISH_MAX_DAMAGE); } },
            { "known_other_traits", [&] { kill_record.learn_other_trait(MonsterMiscType::HAS_FRIENDS); } },
        };
        for (const auto &[name, change] : observation_changes) {
            CAPTURE(name);
            change();
            CHECK_NE(snapshot, MonsterLoreSnapshot(player, monrace));
            kill_record.reset_all();
        }

        {
            auto &population = MonracePopulations::get_instance().get_population(monrace.idx);
            const auto old_max_num = population.get_max_number();
            population.set_max_number(old_max_num + 1);
            CHECK_NE(snapshot, MonsterLoreSnapshot(player, monrace));
            population.set_max_number(old_max_num);
        }
    }

    SUBCASE("Each value of the player and the options is compared")
    {
        auto &world = AngbandWorld::get_instance();
        const auto restore_world = test::scoped_restore(world.wizard, show_lore_summary, depth_in_feet);
        const std::vector<std::pair<std::string_view, std::function<void(bool)>>> changes{
            { "lev", [&player, old = player.lev](bool is_changed) { player.lev = is_changed ? static_cast<PLAYER_LEVEL>(old + 1) : old; } },
            { "max_plv", [&player, old = player.max_plv](bool is_changed) { player.max_plv = is_changed ? static_cast<int16_t>(old + 1) : old; } },
            { "wizard", [&world](bool is_changed) { world.wizard = is_changed; } },
            { "cheat_know", [](bool is_changed) { cheat_know = is_changed; } },
            { "show_lore_summary", [](bool is_changed) { show_lore_summary = is_changed; } },
            { "depth_in_feet", [](bool is_changed) { depth_in_feet = is_changed; } },
        };
        world.wizard = false;
        show_lore_summary = false;
        depth_in_feet = false;
        const MonsterLoreSnapshot snapshot_default(player, monrace);
        for (const auto &[name, change] : changes) {
            CAPTURE(name);
            change(true);
            CHECK_NE(snapshot_default, MonsterLoreSnapshot(player, monrace));
            change(false);
            CHECK_EQ(snapshot_default, MonsterLoreSnapshot(player, monrace));
        }
    }

    SUBCASE("The kind flags are not shown, so they are not compared")
    {
        MonraceRecords::get_instance().get_record(monrace.idx).learn_creature_kind(MonsterKindType::EVIL);
        CHECK_EQ(snapshot, MonsterLoreSnapshot(player, monrace));
    }

    SUBCASE("The sightings are compared")
    {
        MonraceRecords::get_instance().increment_seen_count(monrace.idx);
        CHECK_NE(snapshot, MonsterLoreSnapshot(player, monrace));
    }

    SUBCASE("The hit points are not compared even for a race with the hand of doom")
    {
        // 思い出の破滅の手の威力は固定の文言で、HP によらない
        monrace.ability_flags.set(MonsterAbilityType::HAND_DOOM);
        auto &doom_record = MonraceRecords::get_instance().get_record(monrace.idx);
        doom_record.learn_ability(MonsterAbilityType::HAND_DOOM);
        doom_record.set_seen_spell_kinds_count(MAX_UCHAR);
        const MonsterLoreSnapshot snapshot_doom(player, monrace);
        player.chp = 50;
        CHECK_EQ(snapshot_doom, MonsterLoreSnapshot(player, monrace));
    }
}
