/*!
 * @file x11-terminal-operations.cpp
 * @brief X11 の描画と入力の実装
 * @details 画面の実体は main-x11.cpp にある。この翻訳単位はクラスのメソッドだけを定義する。
 */

#include "main-unix/x11/x11-terminal-operations.h"

struct term_type;

void game_term_nuke_x11(term_type *term);
errr game_term_request_x11(TerminalRequest tr, int value);
errr game_term_curs_x11(int column, int row);
errr game_term_bigcurs_x11(int column, int row);
errr game_term_wipe_x11(int column, int row, int cell_count);
errr game_term_text_x11(TERM_LEN column, TERM_LEN row, int cell_count, TERM_COLOR color, std::string_view text);
errr game_term_pict_x11(TERM_LEN column, TERM_LEN row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
    const std::vector<uint8_t> &background_attributes, std::string_view background_characters);
#ifdef HAVE_LIBPNG
errr game_term_pict_original32_x11(TERM_LEN column, TERM_LEN row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
    const std::vector<uint8_t> &background_attributes, std::string_view background_characters);
#endif

/*!
 * @brief ターミナルの利用を終える
 * @param term 利用を終えるターミナル
 */
void X11TerminalOperations::shutdown(term_type &term)
{
    game_term_nuke_x11(&term);
}

/*!
 * @brief ターミナルへの依頼を処理する
 * @param tr 頼む仕事
 * @param value 仕事に添える値
 * @return 依頼を受けた結果
 */
int X11TerminalOperations::request(TerminalRequest tr, int value)
{
    return game_term_request_x11(tr, value);
}

/*!
 * @brief カーソルを描く
 * @param column 桁
 * @param row 行
 */
void X11TerminalOperations::draw_cursor(int column, int row)
{
    game_term_curs_x11(column, row);
}

/*!
 * @brief 大きいカーソルを描く
 * @param column 桁
 * @param row 行
 */
void X11TerminalOperations::draw_big_cursor(int column, int row)
{
    game_term_bigcurs_x11(column, row);
}

/*!
 * @brief マスを消す
 * @param column 桁
 * @param row 行
 * @param cell_count マス数
 */
void X11TerminalOperations::wipe(int column, int row, int cell_count)
{
    game_term_wipe_x11(column, row, cell_count);
}

/*!
 * @brief 文章を描く
 * @param column 桁
 * @param row 行
 * @param cell_count マス数
 * @param color 色
 * @param text 文章
 */
void X11TerminalOperations::draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text)
{
    game_term_text_x11(column, row, cell_count, color, text);
}

/*!
 * @brief タイルを描く
 * @param column 桁
 * @param row 行
 * @param foreground_attributes 前景の属性
 * @param foreground_characters 前景の文字
 * @param background_attributes 背景の属性
 * @param background_characters 背景の文字
 */
void X11TerminalOperations::draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
    const std::vector<uint8_t> &background_attributes, std::string_view background_characters)
{
    switch (this->pict_kind) {
    case PictKind::TILE:
        game_term_pict_x11(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
        return;
    case PictKind::ORIGINAL32:
#ifdef HAVE_LIBPNG
        game_term_pict_original32_x11(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
#endif
        return;
    case PictKind::NONE:
        return;
    }
}
