/*!
 * @file test-x11-settings-menu.cpp
 * @date 2026/12/19
 * @author Habu
 * @brief X11 版の設定のメニューの項目とキー操作のテスト
 * @details X には依存しない。Windows 版では使わないので、Unix 系だけで実行する。
 */

#ifndef _WIN32

#include "locale/language-switcher.h"
#include "main-unix/x11-settings-menu.h"
#include "main-unix/x11-settings.h"
#include <array>
#include <doctest/doctest.h>
#include <string>
#include <vector>

namespace {
/*!
 * @brief ターミナルの状態を作る
 * @return メインのウィンドウとサブウィンドウ 1 を表示し、ほかは隠した状態
 */
std::array<X11MenuTermState, MAX_TERM_DATA> make_terms()
{
    std::array<X11MenuTermState, MAX_TERM_DATA> terms{};
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        terms[i] = { .title = (i == 0) ? "Hengband" : "Term-" + std::to_string(i), .font = "font" + std::to_string(i), .visible = i < 2 };
    }

    return terms;
}

/*!
 * @brief カーソルのある行の番号を探す
 * @param lines 描く行
 * @return カーソルのある行の番号。無ければ -1
 */
int selected_line(const std::vector<X11MenuLine> &lines)
{
    for (int i = 0; i < static_cast<int>(lines.size()); i++) {
        if (lines[i].selected) {
            return i;
        }
    }

    return -1;
}
}

TEST_CASE("X11 settings menu starts at the common font")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    const auto command = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(command.action, X11MenuAction::LIST_FONTS);
    CHECK_UNARY(command.is_common_font);
    menu.handle_key(X11MenuKey::DOWN);
    const auto main_font = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(main_font.action, X11MenuAction::LIST_FONTS);
    CHECK_UNARY_FALSE(main_font.is_common_font);
    CHECK_EQ(main_font.term_index, 0);
}

TEST_CASE("X11 settings menu resizes the font with the left and right keys")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    const auto common = menu.handle_key(X11MenuKey::RIGHT);
    CHECK_EQ(common.action, X11MenuAction::RESIZE_FONT);
    CHECK_UNARY(common.is_common_font);
    CHECK_EQ(common.step, 1);
    menu.handle_key(X11MenuKey::DOWN);
    const auto smaller = menu.handle_key(X11MenuKey::LEFT);
    CHECK_EQ(smaller.action, X11MenuAction::RESIZE_FONT);
    CHECK_UNARY_FALSE(smaller.is_common_font);
    CHECK_EQ(smaller.term_index, 0);
    CHECK_EQ(smaller.step, -1);
}

TEST_CASE("X11 settings menu toggles a sub window and then reaches its font")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.handle_key(X11MenuKey::DOWN);
    menu.handle_key(X11MenuKey::DOWN);
    const auto toggle = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(toggle.action, X11MenuAction::TOGGLE_WINDOW);
    CHECK_EQ(toggle.term_index, 1);
    menu.handle_key(X11MenuKey::DOWN);
    const auto list = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(list.action, X11MenuAction::LIST_FONTS);
    CHECK_EQ(list.term_index, 1);
}

TEST_CASE("X11 settings menu wraps the cursor and ends with save and close")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.handle_key(X11MenuKey::UP);
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::CLOSE);
    menu.handle_key(X11MenuKey::UP);
    CHECK_EQ(menu.handle_key(X11MenuKey::LEFT).action, X11MenuAction::NONE);
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::SAVE);
    menu.handle_key(X11MenuKey::DOWN);
    menu.handle_key(X11MenuKey::DOWN);
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::LIST_FONTS);
}

TEST_CASE("X11 settings menu offers the common font at the top of the font list of a terminal")
{
    X11SettingsMenu menu;
    auto terms = make_terms();
    terms[1].uses_common_font = true;
    menu.update(terms);
    menu.set_common_font("sans-12");
    menu.show_font_list(1, { "a", "b" }, "b");
    const auto lines = menu.render();
    CHECK_NE(lines[selected_line(lines)].text.find("sans-12"), std::string::npos);
    const auto use_common = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(use_common.action, X11MenuAction::USE_COMMON_FONT);
    CHECK_EQ(use_common.term_index, 1);
    menu.show_font_list(2, { "a", "b" }, "b");
    const auto chosen = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(chosen.action, X11MenuAction::CHOOSE_FONT);
    CHECK_EQ(chosen.term_index, 2);
    CHECK_EQ(chosen.font_name, "b");
}

TEST_CASE("X11 settings menu chooses the common font from its list")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.show_common_font_list({ "a", "b" }, "a");
    menu.handle_key(X11MenuKey::DOWN);
    const auto chosen = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(chosen.action, X11MenuAction::CHOOSE_FONT);
    CHECK_UNARY(chosen.is_common_font);
    CHECK_EQ(chosen.font_name, "b");
}

TEST_CASE("X11 settings menu puts the font type first when it is given")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.set_font_type(true);
    CHECK_NE(menu.render()[2].text.find("TrueType"), std::string::npos);
    CHECK_EQ(menu.handle_key(X11MenuKey::RIGHT).action, X11MenuAction::SWITCH_FONT_TYPE);
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::SWITCH_FONT_TYPE);
    menu.set_font_type(false);
    CHECK_EQ(menu.render()[2].text.find("TrueType"), std::string::npos);
    menu.handle_key(X11MenuKey::DOWN);
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::LIST_FONTS);
}

TEST_CASE("X11 settings menu closes with escape")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    CHECK_EQ(menu.handle_key(X11MenuKey::ESCAPE).action, X11MenuAction::CLOSE);
}

TEST_CASE("X11 settings menu chooses a font from the list")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.show_font_list(1, { "a", "b", "c" }, "b");
    menu.handle_key(X11MenuKey::DOWN);
    const auto command = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(command.action, X11MenuAction::CHOOSE_FONT);
    CHECK_EQ(command.term_index, 1);
    CHECK_EQ(command.font_name, "c");
    CHECK_EQ(menu.handle_key(X11MenuKey::ESCAPE).action, X11MenuAction::CLOSE);
}

TEST_CASE("X11 settings menu finds the current font ignoring case")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.show_font_list(0, { "-misc-fixed", "-sony-fixed" }, "-Sony-Fixed");
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).font_name, "-sony-fixed");
}

TEST_CASE("X11 settings menu goes back from the list with escape")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.show_font_list(0, { "a" }, "z");
    CHECK_EQ(menu.handle_key(X11MenuKey::ESCAPE).action, X11MenuAction::NONE);
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::LIST_FONTS);
}

TEST_CASE("X11 settings menu chooses nothing from an empty list of the common font")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.show_common_font_list({}, "z");
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::NONE);
}

TEST_CASE("X11 settings menu scrolls the list to keep the cursor visible")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    std::vector<std::string> fonts;
    for (int i = 0; i < X11SettingsMenu::LIST_ROWS * 2; i++) {
        fonts.push_back("font" + std::to_string(i));
    }

    menu.show_font_list(0, fonts, "font30");
    const auto lines = menu.render();
    const auto selected = selected_line(lines);
    REQUIRE_NE(selected, -1);
    CHECK_EQ(lines[selected].text, "font30");
    CHECK_EQ(lines.size(), menu.render().size());
    menu.handle_key(X11MenuKey::END);
    CHECK_EQ(lines.size(), menu.render().size());
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).font_name, "font39");
}

TEST_CASE("X11 settings menu shows a message until the next key")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.set_message("saved");
    CHECK_EQ(menu.render().back().text, "saved");
    menu.handle_key(X11MenuKey::DOWN);
    CHECK_UNARY(menu.render().back().text.empty());
}

TEST_CASE("X11 settings menu returns to the top when reset")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.show_font_list(0, { "a" }, "a");
    menu.reset();
    CHECK_EQ(menu.handle_key(X11MenuKey::RIGHT).action, X11MenuAction::RESIZE_FONT);
}

TEST_CASE("X11 settings menu switches the tiles and skips Original32 when it cannot be used")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.set_media({ .graphics = X11Graphics::NONE });
    for (int i = 0; i < 6; i++) {
        menu.handle_key(X11MenuKey::UP);
    }

    const auto lines = menu.render();
    CHECK_NE(lines[selected_line(lines)].text.find(_("\xE3\x82\xBF\xE3\x82\xA4\xE3\x83\xAB", "Tiles")), std::string::npos);
    const auto next = menu.handle_key(X11MenuKey::RIGHT);
    CHECK_EQ(next.action, X11MenuAction::SWITCH_GRAPHICS);
    CHECK_EQ(next.graphics, X11Graphics::ORIGINAL);
    CHECK_EQ(menu.handle_key(X11MenuKey::LEFT).graphics, X11Graphics::ADAM_BOLT);
    menu.set_media({ .graphics = X11Graphics::NONE, .can_use_original32 = true });
    CHECK_EQ(menu.handle_key(X11MenuKey::LEFT).graphics, X11Graphics::ORIGINAL_TERRAIN);
    // 選べないビルドで保存した Original32 を求めているときも、どちらへ押しても「使わない」へ行ける
    menu.set_media({ .graphics = X11Graphics::ORIGINAL_TERRAIN });
    CHECK_EQ(menu.handle_key(X11MenuKey::RIGHT).graphics, X11Graphics::NONE);
    CHECK_EQ(menu.handle_key(X11MenuKey::LEFT).graphics, X11Graphics::NONE);
    menu.set_media({ .graphics = X11Graphics::ADAM_BOLT });
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).graphics, X11Graphics::NONE);
}

TEST_CASE("X11 settings menu toggles the double width tiles, the sound and the music")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.set_media({ .graphics = X11Graphics::ORIGINAL });
    menu.handle_key(X11MenuKey::UP);
    menu.handle_key(X11MenuKey::UP);
    menu.handle_key(X11MenuKey::UP);
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::TOGGLE_MUSIC);
    menu.handle_key(X11MenuKey::UP);
    CHECK_EQ(menu.handle_key(X11MenuKey::LEFT).action, X11MenuAction::TOGGLE_SOUND);
    menu.handle_key(X11MenuKey::UP);
    CHECK_EQ(menu.handle_key(X11MenuKey::RIGHT).action, X11MenuAction::TOGGLE_BIGTILE);
}

TEST_CASE("X11 settings menu shows the doubled map only while Original32 tiles are drawn")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.set_media({ .graphics = X11Graphics::ADAM_BOLT });
    const auto count = menu.render().size();
    menu.set_media({ .graphics = X11Graphics::ORIGINAL_TERRAIN, .can_use_original32 = true });
    CHECK_EQ(menu.render().size(), count);
    menu.set_media({ .graphics = X11Graphics::ORIGINAL_TERRAIN, .can_use_original32 = true, .can_double_map = true });
    CHECK_EQ(menu.render().size(), count + 1);
    for (int i = 0; i < 5; i++) {
        menu.handle_key(X11MenuKey::UP);
    }

    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::TOGGLE_DOUBLE_MAP);
}

TEST_CASE("X11 settings menu keeps the double width tiles while the map is doubled")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.set_media({ .graphics = X11Graphics::ORIGINAL_TERRAIN, .can_use_original32 = true, .can_double_map = true, .bigtile = true, .double_map_size = true });
    for (int i = 0; i < 6; i++) {
        menu.handle_key(X11MenuKey::UP);
    }

    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::NONE);
    CHECK_NE(menu.render().back().text, "");
    menu.set_media({ .graphics = X11Graphics::ORIGINAL_TERRAIN, .can_use_original32 = true, .can_double_map = true, .bigtile = true });
    CHECK_EQ(menu.handle_key(X11MenuKey::ENTER).action, X11MenuAction::TOGGLE_BIGTILE);
}

#endif
