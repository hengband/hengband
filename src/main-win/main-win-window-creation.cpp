/*!
 * @file main-win-window-creation.cpp
 * @brief ウィンドウを作る順番と、作ったあとの表示の決め方
 */

#include "main-win/main-win-window-creation.h"
#include "locale/language-switcher.h"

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
