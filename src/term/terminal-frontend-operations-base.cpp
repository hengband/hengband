/*!
 * @file terminal-frontend-operations-base.cpp
 * @brief フロントエンドが引き受ける描画と入力の既定の操作
 */

#include "term/terminal-frontend-operations-base.h"
#include "term/z-term.h"

/*!
 * @brief ターミナルへの依頼を処理する
 * @param tr 頼む仕事
 * @param value 仕事に添える値
 * @return 未対応を表す 1
 */
int TerminalFrontendOperationsBase::request(TerminalRequest tr, int value)
{
    (void)tr;
    (void)value;
    return 1;
}

/*!
 * @brief 大きいカーソルを描く
 * @param column 桁
 * @param row 行
 * @details 大きいカーソルを用意していないフロントエンドは、通常のカーソルを描く。
 * 中継が外側に付いているときは、そのカーソル記録も残る。
 */
void TerminalFrontendOperationsBase::draw_big_cursor(int column, int row)
{
    game_term->frontend->draw_cursor(column, row);
}

/*!
 * @brief 画面の大きさが変わったときに呼ばれる
 */
void TerminalFrontendOperationsBase::resize()
{
}

/*!
 * @brief フロントエンドをまだ割り当てていないターミナルが使う操作を返す
 */
std::shared_ptr<TerminalFrontendOperationsBase> default_term_frontend_operations()
{
    static const auto operations = std::make_shared<TerminalFrontendNoOperation>();
    return operations;
}
