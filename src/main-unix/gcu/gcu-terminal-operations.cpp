/*!
 * @file gcu-terminal-operations.cpp
 * @brief GCU の描画と入力の実装
 * @details 画面の実体は main-gcu.cpp にある。この翻訳単位はクラスのメソッドだけを定義する。
 */

#include "main-unix/gcu/gcu-terminal-operations.h"
#include "system/h-type.h"
#include <string_view>

struct term_type;

void game_term_init_gcu(term_type *term);
void game_term_nuke_gcu(term_type *term);
errr game_term_request_gcu(TerminalRequest tr, int value);
errr game_term_curs_gcu(int column, int row);
errr game_term_wipe_gcu(int column, int row, int cell_count);
errr game_term_text_gcu(int column, int row, int cell_count, byte color, std::string_view text);

/*!
 * @brief 端末を使い始める
 * @param term 使い始める端末
 */
void GcuTerminalOperations::init(term_type &term)
{
    game_term_init_gcu(&term);
}

/*!
 * @brief 端末を捨てる
 * @param term 捨てる端末
 */
void GcuTerminalOperations::nuke(term_type &term)
{
    game_term_nuke_gcu(&term);
}

/*!
 * @brief 端末への依頼を処理する
 * @param tr 頼む仕事
 * @param value 仕事に添える値
 * @return 依頼を受けた結果
 */
int GcuTerminalOperations::request(TerminalRequest tr, int value)
{
    return game_term_request_gcu(tr, value);
}

/*!
 * @brief カーソルを描く
 * @param column 桁
 * @param row 行
 */
void GcuTerminalOperations::draw_cursor(int column, int row)
{
    game_term_curs_gcu(column, row);
}

/*!
 * @brief マスを消す
 * @param column 桁
 * @param row 行
 * @param cell_count マス数
 */
void GcuTerminalOperations::wipe(int column, int row, int cell_count)
{
    game_term_wipe_gcu(column, row, cell_count);
}

/*!
 * @brief 文章を描く
 * @param column 桁
 * @param row 行
 * @param cell_count マス数
 * @param color 色
 * @param text 文章
 */
void GcuTerminalOperations::draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text)
{
    game_term_text_gcu(column, row, cell_count, color, text);
}
