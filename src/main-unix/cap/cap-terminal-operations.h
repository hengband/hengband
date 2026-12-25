/*!
 * @file cap-terminal-operations.h
 * @brief termcap の描画と入力
 * @details メソッドの定義は main-cap.cpp にある。端末の構造体がそちらの翻訳単位に閉じているためである。
 */

#pragma once

#include "term/terminal-frontend-operations-base.h"
#include <memory>

/*!
 * @brief termcap の描画と入力
 */
class CapTerminalOperations : public TerminalFrontendNoOperation {
public:
    void init(term_type &term) override;
    void nuke(term_type &term) override;
    int request(TerminalRequest tr, int value) override;
    void draw_cursor(int column, int row) override;
    void wipe(int column, int row, int cell_count) override;
    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override;
};

/*!
 * @brief termcap の描画と入力を返す
 * @return この端末の実装
 */
inline std::shared_ptr<TerminalFrontendOperationsBase> cap_terminal_operations()
{
    static const auto operations = std::make_shared<CapTerminalOperations>();
    return operations;
}
