/*!
 * @file main-win-window-defaults.cpp
 * @brief ウィンドウを作る前の、ターミナルの初期値
 */

#include "main-win/main-win-window-defaults.h"
#include "term/gameterm.h"
#include <array>
#include <string_view>
#define NOMINMAX
#include <windows.h>

namespace {

//! 各ターミナルのウィンドウ名。Windows API へは .data() で渡す
constexpr std::array<std::wstring_view, MAX_TERM_DATA> term_names = {
    L"Hengband",
    L"Term-1",
    L"Term-2",
    L"Term-3",
    L"Term-4",
    L"Term-5",
    L"Term-6",
    L"Term-7",
};

constexpr auto main_window_style = WS_OVERLAPPED | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CAPTION | WS_VISIBLE;
constexpr auto sub_window_style = WS_OVERLAPPED | WS_THICKFRAME | WS_SYSMENU;
constexpr auto sub_window_extended_style = WS_EX_TOOLWINDOW;

static_assert(main_window_style == 0x10CF0000L);
static_assert(sub_window_style == 0x000C0000L);
static_assert(sub_window_extended_style == 0x00000080L);

}

/*!
 * @brief ターミナル番号を覚える
 * @param index 0 がメイン、1 以降がサブ。0 から MAX_TERM_DATA 未満
 */
WindowDefaults::WindowDefaults(int index)
    : term_index(index)
{
}

/*!
 * @brief 設定を読む前の初期配置を返す
 * @return 名前、行数、桁数、表示、四辺同じ余白、位置、位置固定
 * @details メインは最小の行数と桁数で余白 2。サブは既定の行数と桁数で余白 1、最初は隠す。位置はどちらも (7 - 番号) マス。
 */
WindowInitialGeometry WindowDefaults::geometry() const
{
    const auto main_window = this->term_index == 0;
    const auto place = 7 - this->term_index;
    WindowInitialGeometry geometry;
    geometry.name = term_names[this->term_index];
    geometry.rows = main_window ? MAIN_TERM_MIN_ROWS : TERM_DEFAULT_ROWS;
    geometry.cols = main_window ? MAIN_TERM_MIN_COLS : TERM_DEFAULT_COLS;
    geometry.visible = main_window;
    geometry.margin = main_window ? 2U : 1U;
    geometry.pos_x = static_cast<std::uint32_t>(place * 30);
    geometry.pos_y = static_cast<std::uint32_t>(place * 20);
    geometry.position_fixed = false;
    return geometry;
}

/*!
 * @brief 設定を読んだ後のスタイルを返す
 * @return メインは枠付きの表示ウィンドウ。サブはツールウィンドウで、表示フラグは変えない
 */
WindowStyle WindowDefaults::style() const
{
    WindowStyle style;
    if (this->term_index == 0) {
        style.style = static_cast<unsigned long>(main_window_style);
        style.extended_style = 0;
        style.force_visible = true;
        return style;
    }

    style.style = static_cast<unsigned long>(sub_window_style);
    style.extended_style = static_cast<unsigned long>(sub_window_extended_style);
    style.force_visible = false;
    return style;
}
