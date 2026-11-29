/*!
 * @brief IniPreferences のテスト
 * @details ウィンドウやモニタは使わない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-preference.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>

TEST_CASE("IniPreferences::allows_save writes unless a UTF-16 ini is required and missing")
{
    CHECK_UNARY(IniPreferences::allows_save(false, false));
    CHECK_UNARY(IniPreferences::allows_save(true, false));
    CHECK_UNARY_FALSE(IniPreferences::allows_save(false, true));
    CHECK_UNARY(IniPreferences::allows_save(true, true));
}

TEST_CASE("IniPreferences::clamp_index keeps a volume index inside the table")
{
    CHECK_EQ(IniPreferences::clamp_index(-1, 3), 0);
    CHECK_EQ(IniPreferences::clamp_index(0, 3), 0);
    CHECK_EQ(IniPreferences::clamp_index(2, 3), 2);
    CHECK_EQ(IniPreferences::clamp_index(4, 3), 3);
    CHECK_EQ(IniPreferences::clamp_index(0, 0), 0);
}

TEST_CASE("IniPreferences formats flags and numbers the way the ini file stores them")
{
    CHECK_EQ(IniPreferences::flag(true), "1");
    CHECK_EQ(IniPreferences::flag(false), "0");
    CHECK_EQ(IniPreferences::number(15), "15");
    CHECK_EQ(IniPreferences::number(-3), "-3");
}

TEST_CASE("IniPreferences::background_file_to_store uses bg.bmp when the wallpaper path is empty")
{
    CHECK_EQ(IniPreferences::background_file_to_store({}), "bg.bmp");
    CHECK_EQ(IniPreferences::background_file_to_store("wall.bmp"), "wall.bmp");
}

TEST_CASE("IniPreferences::save_file_to_store makes a path under the lib directory relative")
{
    const auto directory = std::string(R"(C:\Hengband\lib)");
    // 末尾の "\lib" を外した残りが "\lib\save\..." なので、".\\" の後ろにバックスラッシュがもう一つ残る。
    CHECK_EQ(IniPreferences::save_file_to_store(directory, R"(C:\Hengband\lib\save\hero)"), R"(.\\lib\save\hero)");
    CHECK_EQ(IniPreferences::save_file_to_store(directory, R"(D:\other\save\hero)"), R"(D:\other\save\hero)");
}

TEST_CASE("IniPreferences::save_file_from_store joins a relative path above the lib directory")
{
    const auto directory = std::filesystem::path(R"(C:\Hengband\lib)");
    CHECK_EQ(IniPreferences::save_file_from_store(directory, R"(.\\lib\save\hero)"), directory.parent_path().parent_path() / R"(\lib\save\hero)");
    CHECK_EQ(IniPreferences::save_file_from_store(directory, R"(D:\other\save\hero)"), std::filesystem::path(R"(D:\other\save\hero)"));
}

TEST_CASE("IniPreferences::term_for_save skips a term whose window is closed")
{
    const TermPreferenceInput window;
    CHECK_UNARY_FALSE(IniPreferences::term_for_save(0, window, 80, 24).has_value());
}

TEST_CASE("IniPreferences::term_for_save stores the main term in normal cells and the subterm in its own cells")
{
    TermPreferenceInput window;
    window.open = true;
    window.visible = true;
    window.position_fixed = true;
    window.font = std::string("Courier");
    window.font_wid = 8;
    window.font_hgt = 16;
    window.font_wgt = 400;
    window.tile_wid = 8;
    window.tile_hgt = 16;
    window.cols = 40;
    window.rows = 20;
    window.maximized = true;
    window.position_x = 12;
    window.position_y = 34;

    const auto main_term = IniPreferences::term_for_save(0, window, 80, 24);
    REQUIRE_UNARY(main_term.has_value());
    CHECK_UNARY_FALSE(main_term->write_visible);
    REQUIRE_UNARY(main_term->font.has_value());
    CHECK_EQ(*main_term->font, "Courier");
    CHECK_EQ(main_term->cols, 80);
    CHECK_EQ(main_term->rows, 24);
    CHECK_UNARY(main_term->write_maximized);
    CHECK_UNARY(main_term->maximized);
    CHECK_EQ(main_term->position_x, 12);
    CHECK_EQ(main_term->position_y, 34);
    CHECK_UNARY_FALSE(main_term->write_position_fixed);

    const auto subterm = IniPreferences::term_for_save(1, window, 80, 24);
    REQUIRE_UNARY(subterm.has_value());
    CHECK_UNARY(subterm->write_visible);
    CHECK_UNARY(subterm->visible);
    CHECK_EQ(subterm->cols, 40);
    CHECK_EQ(subterm->rows, 20);
    CHECK_UNARY_FALSE(subterm->write_maximized);
    CHECK_UNARY(subterm->write_position_fixed);
    CHECK_UNARY(subterm->position_fixed);
}

TEST_CASE("IniPreferences::interpret_term restores a position only when it is on a monitor")
{
    TermLoadInput input;
    input.visible = true;
    input.font = "Courier";
    input.font_wid = 0;
    input.font_hgt = 15;
    input.cols = 80;
    input.rows = 24;
    input.maximized = true;
    input.position_x = 5;
    input.position_y = 6;
    input.position_fixed = true;

    IniPreferences preferences;
    const auto main_term = preferences.interpret_term(0, input, true);
    CHECK_UNARY_FALSE(main_term.apply_visible);
    CHECK_UNARY(main_term.apply_maximized);
    CHECK_UNARY(main_term.maximized);
    CHECK_UNARY(main_term.apply_position);
    CHECK_EQ(main_term.position_x, 5);
    CHECK_EQ(main_term.position_y, 6);
    CHECK_UNARY_FALSE(main_term.apply_position_fixed);
    CHECK_EQ(preferences.normal_columns(), 80);
    CHECK_EQ(preferences.normal_rows(), 24);

    const auto hidden = preferences.interpret_term(0, input, false);
    CHECK_UNARY_FALSE(hidden.apply_position);

    input.cols = 60;
    input.rows = 30;
    const auto subterm = preferences.interpret_term(2, input, true);
    CHECK_UNARY(subterm.apply_visible);
    CHECK_UNARY(subterm.visible);
    CHECK_UNARY_FALSE(subterm.apply_maximized);
    CHECK_UNARY(subterm.apply_position_fixed);
    CHECK_UNARY(subterm.position_fixed);
    CHECK_EQ(subterm.font, "Courier");
    CHECK_EQ(subterm.font_hgt, 15);
    CHECK_EQ(preferences.normal_columns(), 60);
    CHECK_EQ(preferences.normal_rows(), 30);
}

TEST_CASE("IniPreferences::term_for_save keeps a missing font as an empty ini value")
{
    TermPreferenceInput window;
    window.open = true;
    const auto record = IniPreferences::term_for_save(1, window, 80, 24);
    REQUIRE_UNARY(record.has_value());
    CHECK_UNARY_FALSE(record->font.has_value());
}

#endif
