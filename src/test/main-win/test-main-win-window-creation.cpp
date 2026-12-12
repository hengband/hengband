/*!
 * @file test-main-win-window-creation.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウ作成の判断と、作る前の初期値のテスト
 * @details ウィンドウは作らない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-window-creation.h"
#include "system/gamevalue.h"
#include "term/gameterm.h"

#define NOMINMAX
#include <windows.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

TEST_CASE("Window creation order places sub windows before the main window")
{
    const auto order = WindowCreationOrder::indices();
    CHECK_EQ(order.size(), static_cast<std::size_t>(MAX_TERM_DATA));
    for (auto step = 0; step < MAX_TERM_DATA; ++step) {
        CHECK_EQ(order[static_cast<std::size_t>(step)], MAX_TERM_DATA - 1 - step);
    }
    CHECK_EQ(order.back(), 0);
}

TEST_CASE("Hidden sub window is not shown or activated")
{
    for (const auto fixed : { false, true }) {
        const auto presentation = SubWindowPresentationPlan(false, fixed).presentation();
        CHECK_UNARY_FALSE(presentation.show);
        CHECK_UNARY_FALSE(presentation.activate);
    }
}

TEST_CASE("Visible sub window is shown and activated")
{
    for (const auto fixed : { false, true }) {
        const auto presentation = SubWindowPresentationPlan(true, fixed).presentation();
        CHECK_UNARY(presentation.show);
        CHECK_UNARY(presentation.activate);
    }
}

TEST_CASE("Sub window layer follows the fixed position flag")
{
    for (const auto shown : { false, true }) {
        const auto fixed = SubWindowPresentationPlan(shown, true).presentation();
        const auto unfixed = SubWindowPresentationPlan(shown, false).presentation();
        CHECK_EQ(fixed.z_order, SubWindowZOrder::Topmost);
        CHECK_EQ(unfixed.z_order, SubWindowZOrder::OwnWindow);
    }
}

TEST_CASE("Tile size falls back to the font when unset")
{
    const auto pixels = TileSizeFallback(0, 0, 8, 16).pixels();
    CHECK_EQ(pixels.width, 8);
    CHECK_EQ(pixels.height, 16);
}

TEST_CASE("Tile size keeps a positive requested size on each axis")
{
    const auto pixels = TileSizeFallback(0, 20, 8, 16).pixels();
    CHECK_EQ(pixels.width, 8);
    CHECK_EQ(pixels.height, 20);

    const auto both = TileSizeFallback(10, 20, 8, 16).pixels();
    CHECK_EQ(both.width, 10);
    CHECK_EQ(both.height, 20);
}

TEST_CASE("Main window title follows the language")
{
    const auto title = MainWindowTitle(L"Term-1").text();
#ifdef JP
    CHECK_EQ(std::wstring(title), std::wstring(L"変愚蛮怒"));
#else
    CHECK_EQ(std::wstring(title), std::wstring(L"Term-1"));
#endif
}

TEST_CASE("Terminal font charset follows the language")
{
#ifdef JP
    CHECK_EQ(TerminalFont::charset(), TerminalFontCharset::ShiftJis);
#else
    CHECK_EQ(TerminalFont::charset(), TerminalFontCharset::Default);
#endif
}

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
