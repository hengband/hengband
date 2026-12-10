/*!
 * @file main-win-window-creation.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウを作る順番と、作る前の初期値
 */

#include "main-win/main-win-window-creation.h"
#include "locale/language-switcher.h"
#include "term/gameterm.h"
#include <array>
#include <string_view>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief 表示と位置固定を覚える
 * @param shown ウィンドウを表示する
 * @param fixed 位置を固定し、最前面に置く
 */
SubWindowPresentationPlan::SubWindowPresentationPlan(const bool shown, const bool fixed)
    : visible(shown)
    , position_fixed(fixed)
{
}

/*!
 * @brief サブウィンドウを作ったあとの表示を返す
 * @return 表示するときだけ出し、前面にもする。位置を固定するときは最前面
 */
SubWindowPresentation SubWindowPresentationPlan::presentation() const
{
    SubWindowPresentation presentation;
    presentation.show = this->visible;
    presentation.activate = this->visible;
    presentation.z_order = this->position_fixed ? SubWindowZOrder::Topmost : SubWindowZOrder::OwnWindow;
    return presentation;
}

/*!
 * @brief タイル寸法とフォント寸法を覚える
 * @param requested_tile_width 指定されたタイル幅。0 は未指定
 * @param requested_tile_height 指定されたタイル高さ。0 は未指定
 * @param measured_font_width フォントの幅
 * @param measured_font_height フォントの高さ
 */
TileSizeFallback::TileSizeFallback(const int requested_tile_width, const int requested_tile_height, const int measured_font_width, const int measured_font_height)
    : tile_width(requested_tile_width)
    , tile_height(requested_tile_height)
    , font_width(measured_font_width)
    , font_height(measured_font_height)
{
}

/*!
 * @brief 使うタイル寸法を返す
 * @return 幅と高さは別々に、0 のときだけフォント寸法を使う
 */
TilePixels TileSizeFallback::pixels() const
{
    TilePixels pixels;
    pixels.width = this->tile_width != 0 ? this->tile_width : this->font_width;
    pixels.height = this->tile_height != 0 ? this->tile_height : this->font_height;
    return pixels;
}

/*!
 * @brief 言語に合う文字セットを返す
 * @return 日本語版は Shift_JIS、英語版は既定
 */
TerminalFontCharset TerminalFont::charset()
{
#ifdef JP
    return TerminalFontCharset::ShiftJis;
#else
    return TerminalFontCharset::Default;
#endif
}

/*!
 * @brief 英語版で使うウィンドウ名を覚える
 * @param english_name 英語版のタイトル。日本語版では使わない
 */
MainWindowTitle::MainWindowTitle(std::wstring_view english_name)
    : window_name(english_name)
{
}

/*!
 * @brief メインウィンドウのタイトルを返す
 * @return 日本語版は「変愚蛮怒」、英語版は覚えたウィンドウ名
 */
std::wstring_view MainWindowTitle::text() const
{
    return _(L"変愚蛮怒", this->window_name);
}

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
