#pragma once
/*!
 * @file terminal-frontend-operations-base.h
 * @brief フロントエンドが引き受ける描画と入力の操作
 */

#include "system/h-type.h"
#include "term/term-color-types.h"
#include "term/terminal-request.h"
#include <memory>
#include <string_view>
#include <vector>

struct term_type;

/*!
 * @brief フロントエンドの描画と入力
 * @details ターミナルは操作の実装を 1 つだけ指す。中継や画面サイズの変更は、この型を継承して内側へ転送する。
 * 引数を使わない既定は持たない。未対応の依頼、大きいカーソル、画面サイズの変更、内側の操作だけ既定を持つ。
 */
class TerminalFrontendOperationsBase {
public:
    virtual ~TerminalFrontendOperationsBase() = default;

    /*!
     * @brief ターミナルを使い始める
     * @param term 使い始めるターミナル
     */
    virtual void initialize(term_type &term) = 0;

    /*!
     * @brief ターミナルの利用を終える
     * @param term 利用を終えるターミナル
     */
    virtual void shutdown(term_type &term) = 0;

    /*!
     * @brief 利用者向けの操作を行う
     * @param code 操作の番号
     */
    virtual void perform_user_action(int code) = 0;

    virtual int request(TerminalRequest tr, int value);

    /*!
     * @brief カーソルを描く
     * @param column 桁
     * @param row 行
     */
    virtual void draw_cursor(int column, int row) = 0;

    virtual void draw_big_cursor(int column, int row);

    /*!
     * @brief マスを消す
     * @param column 桁
     * @param row 行
     * @param cell_count マス数
     */
    virtual void wipe(int column, int row, int cell_count) = 0;

    /*!
     * @brief 文章を描く
     * @param column 桁
     * @param row 行
     * @param cell_count マス数
     * @param color 色
     * @param text 文章。終端より前の NUL を含められる
     */
    virtual void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) = 0;

    virtual void resize();

    /*!
     * @brief タイルを描く
     * @param column 桁
     * @param row 行
     * @param foreground_attributes 前景の属性
     * @param foreground_characters 前景の文字
     * @param background_attributes 背景の属性
     * @param background_characters 背景の文字
     */
    virtual void draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
        const std::vector<uint8_t> &background_attributes, std::string_view background_characters) = 0;

    /*!
     * @brief 包んでいる内側の操作を返す
     * @return 内側が無ければ空
     */
    virtual std::shared_ptr<TerminalFrontendOperationsBase> next_operations() const
    {
        return nullptr;
    }
};

/*!
 * @brief 描画も入力も行わないフロントエンド
 * @details ターミナルを作り始めたときと、描画しない派生が使う。
 */
class TerminalFrontendNoOperation : public TerminalFrontendOperationsBase {
public:
    void initialize(term_type &) override
    {
    }

    void shutdown(term_type &) override
    {
    }

    void perform_user_action(int) override
    {
    }

    void draw_cursor(int, int) override
    {
    }

    void wipe(int, int, int) override
    {
    }

    void draw_text(int, int, int, TERM_COLOR, std::string_view) override
    {
    }

    void draw_tile(int, int, const std::vector<uint8_t> &, std::string_view, const std::vector<uint8_t> &, std::string_view) override
    {
    }
};

/*!
 * @brief フロントエンドをまだ割り当てていないターミナルが使う操作を返す
 */
std::shared_ptr<TerminalFrontendOperationsBase> default_term_frontend_operations();
