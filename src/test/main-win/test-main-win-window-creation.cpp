/*!
 * @brief ウィンドウ作成の判断のテスト
 * @details ウィンドウは作らない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-window-creation.h"
#include "system/gamevalue.h"

#include <doctest/doctest.h>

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

#endif
