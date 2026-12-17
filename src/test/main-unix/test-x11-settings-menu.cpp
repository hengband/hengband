/*!
 * @file test-x11-settings-menu.cpp
 * @date 2026/12/17
 * @author Habu
 * @brief X11 版の設定のメニューの項目とキー操作のテスト
 * @details X には依存しない。Windows 版では使わないので、Unix 系だけで実行する。
 */

#ifndef _WIN32

#include "main-unix/x11-settings-menu.h"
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

TEST_CASE("X11 settings menu starts at the font of the main window")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    const auto command = menu.handle_key(X11MenuKey::ENTER);
    CHECK_EQ(command.action, X11MenuAction::LIST_FONTS);
    CHECK_EQ(command.term_index, 0);
}

TEST_CASE("X11 settings menu resizes the font with the left and right keys")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    const auto larger = menu.handle_key(X11MenuKey::RIGHT);
    CHECK_EQ(larger.action, X11MenuAction::RESIZE_FONT);
    CHECK_EQ(larger.term_index, 0);
    CHECK_EQ(larger.step, 1);
    CHECK_EQ(menu.handle_key(X11MenuKey::LEFT).step, -1);
}

TEST_CASE("X11 settings menu toggles a sub window and then reaches its font")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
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

TEST_CASE("X11 settings menu chooses nothing from an empty list")
{
    X11SettingsMenu menu;
    menu.update(make_terms());
    menu.show_font_list(0, {}, "z");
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

#endif
