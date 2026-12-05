/*!
 * @brief ウィンドウ初期値のテスト
 * @details ウィンドウは作らない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-window-defaults.h"
#include "term/gameterm.h"

#define NOMINMAX
#include <windows.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

TEST_CASE("Window defaults before preferences use the main window minimum")
{
    const WindowDefaults defaults(0);
    const auto geometry = defaults.geometry();
    CHECK_EQ(std::wstring(geometry.name), std::wstring(L"Hengband"));
    CHECK_EQ(geometry.rows, MAIN_TERM_MIN_ROWS);
    CHECK_EQ(geometry.cols, MAIN_TERM_MIN_COLS);
    CHECK_UNARY(geometry.visible);
    CHECK_EQ(geometry.margin, std::uint32_t{ 2 });
    CHECK_EQ(geometry.pos_x, std::uint32_t{ 7 * 30 });
    CHECK_EQ(geometry.pos_y, std::uint32_t{ 7 * 20 });
    CHECK_UNARY_FALSE(geometry.position_fixed);
}

TEST_CASE("Window defaults before preferences hide a sub window")
{
    const WindowDefaults defaults(3);
    const auto geometry = defaults.geometry();
    CHECK_EQ(std::wstring(geometry.name), std::wstring(L"Term-3"));
    CHECK_EQ(geometry.rows, TERM_DEFAULT_ROWS);
    CHECK_EQ(geometry.cols, TERM_DEFAULT_COLS);
    CHECK_UNARY_FALSE(geometry.visible);
    CHECK_EQ(geometry.margin, std::uint32_t{ 1 });
    CHECK_EQ(geometry.pos_x, std::uint32_t{ 4 * 30 });
    CHECK_EQ(geometry.pos_y, std::uint32_t{ 4 * 20 });
    CHECK_UNARY_FALSE(geometry.position_fixed);
}

TEST_CASE("Window defaults place each sub window by its index")
{
    for (auto index = 1; index < MAX_TERM_DATA; ++index) {
        const WindowDefaults defaults(index);
        const auto geometry = defaults.geometry();
        const auto place = 7 - index;
        CHECK_EQ(geometry.pos_x, static_cast<std::uint32_t>(place * 30));
        CHECK_EQ(geometry.pos_y, static_cast<std::uint32_t>(place * 20));
        CHECK_EQ(geometry.margin, std::uint32_t{ 1 });
        CHECK_UNARY_FALSE(geometry.visible);
        CHECK_UNARY_FALSE(geometry.position_fixed);
    }
}

TEST_CASE("Window style after preferences forces the main window visible")
{
    const WindowDefaults defaults(0);
    const auto style = defaults.style();
    const auto expected_style = static_cast<unsigned long>(WS_OVERLAPPED | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CAPTION | WS_VISIBLE);
    CHECK_EQ(style.style, expected_style);
    CHECK_EQ(style.extended_style, 0UL);
    CHECK_UNARY(style.force_visible);
}

TEST_CASE("Window style after preferences leaves a sub window visibility alone")
{
    const auto expected_style = static_cast<unsigned long>(WS_OVERLAPPED | WS_THICKFRAME | WS_SYSMENU);
    const auto expected_extended = static_cast<unsigned long>(WS_EX_TOOLWINDOW);
    for (auto index = 1; index < MAX_TERM_DATA; ++index) {
        const WindowDefaults defaults(index);
        const auto style = defaults.style();
        CHECK_EQ(style.style, expected_style);
        CHECK_EQ(style.extended_style, expected_extended);
        CHECK_UNARY_FALSE(style.force_visible);
    }
}

#endif
