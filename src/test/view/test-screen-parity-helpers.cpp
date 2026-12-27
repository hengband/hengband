/*!
 * @file test-screen-parity-helpers.cpp
 * @brief 画面表示とボット向けJSON出力が共有する判定関数のテスト
 *
 * キャラクター画面の技能評価、下部の状態表示の項目判定、アイテム表記の「充填中」判定を検証する。
 * いずれもJSON出力が画面と同じ値を出すために画面側から切り出した関数である。
 */

#include "avatar/avatar.h"
#include "bot/bot-json-output.h"
#include "flavor/flavor-describer.h"
#include "game-option/text-display-options.h"
#include "mutation/mutation-flag-types.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "test/scoped-restore.h"
#include "view/status-bars-table.h"
#include "view/status-first-page.h"
#include "window/main-window-stat-poster.h"
#include <cstddef>
#include <doctest/doctest.h>
#include <memory>
#include <nlohmann/json.hpp>

TEST_CASE("Skill ratings are classified exactly as the character sheet prints them")
{
    CHECK_EQ(classify_skill_rating(-1, 12).first, SkillRating::VERY_BAD);
    CHECK_EQ(classify_skill_rating(0, 12).first, SkillRating::BAD);
    CHECK_EQ(classify_skill_rating(23, 12).first, SkillRating::BAD);
    CHECK_EQ(classify_skill_rating(24, 12).first, SkillRating::POOR);
    CHECK_EQ(classify_skill_rating(36, 12).first, SkillRating::FAIR);
    CHECK_EQ(classify_skill_rating(59, 12).first, SkillRating::FAIR);
    CHECK_EQ(classify_skill_rating(60, 12).first, SkillRating::GOOD);
    CHECK_EQ(classify_skill_rating(72, 12).first, SkillRating::VERY_GOOD);
    CHECK_EQ(classify_skill_rating(84, 12).first, SkillRating::EXCELLENT);
    CHECK_EQ(classify_skill_rating(108, 12).first, SkillRating::SUPERB);
    CHECK_EQ(classify_skill_rating(168, 12).first, SkillRating::HEROIC);
    CHECK_EQ(classify_skill_rating(215, 12).first, SkillRating::HEROIC);

    const auto [legendary, level] = classify_skill_rating(12 * 20, 12);
    CHECK_EQ(legendary, SkillRating::LEGENDARY);
    CHECK_EQ(level, 7);

    // 基準比が0以下なら1として扱う (ゼロ除算しない)
    CHECK_EQ(classify_skill_rating(5, 0).first, SkillRating::GOOD);
}

TEST_CASE("Skill rating text carries the number only while show_actual_value is on")
{
    const auto restore = test::scoped_restore(show_actual_value);
    show_actual_value = false;
    const auto [hidden_text, hidden_color] = describe_skill_rating(60, 12);
    CHECK_EQ(hidden_text, _("良い", "Good"));
    CHECK_EQ(hidden_color, TERM_YELLOW);

    show_actual_value = true;
    const auto [shown_text, shown_color] = describe_skill_rating(60, 12);
    CHECK_EQ(shown_text, std::string(" 60-") + _("良い", "Good"));
    CHECK_EQ(shown_color, TERM_YELLOW);
}

TEST_CASE("Invalid virtue types use the no-information text without throwing")
{
    const auto restore = test::scoped_restore(show_actual_value);
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    player_ptr->virtues[0] = 25;
    for (const auto show_value : { false, true }) {
        show_actual_value = show_value;
        for (const auto type : { Virtue::NONE, static_cast<Virtue>(-1), Virtue::MAX, static_cast<Virtue>(static_cast<int>(Virtue::MAX) + 1) }) {
            player_ptr->vir_types[0] = type;
            CHECK_EQ(describe_virtue(player_ptr, 0), _("おっと。の情報なし。", "Oops. No info about ."));
        }
    }
}

TEST_CASE("Registered virtue descriptions retain their name and optional numeric value")
{
    const auto restore = test::scoped_restore(show_actual_value);
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    player_ptr->virtues[0] = 25;
    for (const auto &[type, name] : virtue_names) {
        if (type == Virtue::NONE) {
            continue;
        }
        player_ptr->vir_types[0] = type;
        const auto expected = _("[" + name + "]の中徳者", "You are virtuous in " + name + ".");
        show_actual_value = false;
        CHECK_EQ(describe_virtue(player_ptr, 0), expected);
        show_actual_value = true;
        CHECK_EQ(describe_virtue(player_ptr, 0), expected + " (25)");
    }
}

TEST_CASE("Status bar flags follow the timed effects the status bar draws")
{
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    CHECK_UNARY_FALSE(collect_status_bar_flags(player_ptr).test(BAR_LEVITATE));
    player_ptr->tim_levitation = 10;
    player_ptr->word_recall = 15;
    player_ptr->tim_res_time = 3;
    const auto flags = collect_status_bar_flags(player_ptr);
    CHECK_UNARY(flags.test(BAR_LEVITATE));
    CHECK_UNARY(flags.test(BAR_RECALL));
    CHECK_UNARY(flags.test(BAR_RESTIME));
    CHECK_UNARY_FALSE(flags.test(BAR_ULTIMATE));
}

TEST_CASE("DeathRealmStatusBar::collect_flags sets one flag for each timed effect")
{
    CHECK_UNARY(DeathRealmStatusBar::collect_flags(false, false, false, false).none());

    SUBCASE("night sight")
    {
        const auto flags = DeathRealmStatusBar::collect_flags(true, false, false, false);
        CHECK_UNARY(flags.test(BAR_NIGHTSIGHT));
        CHECK_EQ(flags.count(), size_t{ 1 });
    }

    SUBCASE("horror resistance")
    {
        const auto flags = DeathRealmStatusBar::collect_flags(false, true, false, false);
        CHECK_UNARY(flags.test(BAR_RESHORROR));
        CHECK_EQ(flags.count(), size_t{ 1 });
    }

    SUBCASE("dark aura")
    {
        const auto flags = DeathRealmStatusBar::collect_flags(false, false, true, false);
        CHECK_UNARY(flags.test(BAR_SHDARK));
        CHECK_EQ(flags.count(), size_t{ 1 });
    }

    SUBCASE("reaper hand")
    {
        const auto flags = DeathRealmStatusBar::collect_flags(false, false, false, true);
        CHECK_UNARY(flags.test(BAR_REAPER));
        CHECK_EQ(flags.count(), size_t{ 1 });
    }

    SUBCASE("all effects")
    {
        const auto flags = DeathRealmStatusBar::collect_flags(true, true, true, true);
        CHECK_UNARY(flags.test(BAR_NIGHTSIGHT));
        CHECK_UNARY(flags.test(BAR_RESHORROR));
        CHECK_UNARY(flags.test(BAR_SHDARK));
        CHECK_UNARY(flags.test(BAR_REAPER));
        CHECK_EQ(flags.count(), size_t{ 4 });
    }
}

TEST_CASE("Non-rod items show a single '(charging)' without the remaining turns")
{
    ItemEntity item;
    CHECK_EQ(calc_displayed_charging_count(item), 0);
    item.timeout = 123;
    CHECK_EQ(calc_displayed_charging_count(item), 1);
    CHECK_UNARY_FALSE(calc_displayed_lamp_turns(item).has_value());
}

TEST_CASE("Bot proficiency numbers follow independent normal and debug visibility")
{
    CHECK_UNARY(make_bot_proficiency_values_json(1234, 1000, false, false).empty());
    const auto debug_only = make_bot_proficiency_values_json(1234, 1000, false, true);
    CHECK_EQ(debug_only.at("debug_exp"), 1234);
    CHECK_UNARY_FALSE(debug_only.contains("exp"));
    CHECK_UNARY_FALSE(debug_only.contains("max"));
    const auto normal = make_bot_proficiency_values_json(1234, 1000, true, false);
    CHECK_EQ(normal.at("exp"), 1234);
    CHECK_EQ(normal.at("max"), 1000);
    CHECK_UNARY_FALSE(normal.contains("debug_exp"));
    const auto capped = make_bot_proficiency_values_json(1234, 1000, true, true, true);
    CHECK_EQ(capped.at("exp"), 1000);
    CHECK_EQ(capped.at("debug_exp"), 1234);
    const auto masked = make_bot_proficiency_values_json(1234, 1000, false, true, true);
    CHECK_UNARY_FALSE(masked.contains("exp"));
    CHECK_EQ(masked.at("debug_exp"), 1234);
}

TEST_CASE("Bot character speed hides a base value during lightspeed and ignores it while riding")
{
    const auto normal = make_bot_character_speed_json(25, 10, false, false);
    CHECK_EQ(normal.at("base"), 15);
    CHECK_EQ(normal.at("temporary"), 10);
    CHECK_UNARY_FALSE(normal.at("lightspeed").get<bool>());
    const auto lightspeed = make_bot_character_speed_json(99, 99, true, false);
    CHECK_UNARY(lightspeed.at("base").is_null());
    CHECK_EQ(lightspeed.at("temporary"), 99);
    CHECK_UNARY(lightspeed.at("lightspeed").get<bool>());
    const auto riding = make_bot_character_speed_json(25, 10, true, true);
    CHECK_EQ(riding.at("base"), 15);
    CHECK_UNARY_FALSE(riding.at("lightspeed").get<bool>());
    CHECK_UNARY(riding.at("riding").get<bool>());
}

TEST_CASE("Displayed melee rounds hide inactive hands and discard fractional damage")
{
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    player_ptr->num_blow[0] = 3;
    player_ptr->num_blow[1] = 1;
    const int damage[2] = { 125, 734 };
    const auto melee = calc_displayed_melee_statistics(player_ptr, damage);
    CHECK_EQ(melee.blows[0], 3);
    CHECK_EQ(melee.blows[1], 0);
    CHECK_EQ(melee.blows[2], 0);
    CHECK_EQ(melee.damage_per_round[0], 3);
    CHECK_EQ(melee.damage_per_round[1], 0);
    CHECK_UNARY_FALSE(melee.damage_nil);
    for (const auto mutation : { PlayerMutationType::HORNS, PlayerMutationType::SCOR_TAIL, PlayerMutationType::BEAK, PlayerMutationType::TRUNK, PlayerMutationType::TENTACLES }) {
        player_ptr->muta.set(mutation);
    }
    CHECK_EQ(calc_displayed_melee_blows(player_ptr)[2], 5);
    const int zero_damage[2] = { 0, 0 };
    CHECK_UNARY(calc_displayed_melee_statistics(player_ptr, zero_damage).damage_nil);
}
