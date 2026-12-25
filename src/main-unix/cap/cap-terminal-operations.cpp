/*!
 * @file cap-terminal-operations.cpp
 * @brief termcap の描画と入力の実装
 */

#include "main-unix/cap/cap-terminal-operations.h"
#include "system/h-type.h"
#include "term/terminal-request.h"
#include "term/z-term.h"

void game_term_init_cap(term_type *initialized);
void game_term_nuke_cap(term_type *initialized);
errr game_term_request_cap(TerminalRequest tr, int value);
errr game_term_curs_cap(int column, int row);
errr game_term_wipe_cap(int column, int row, int cell_count);
errr game_term_text_cap(int column, int row, int cell_count, byte color, std::string_view text);

namespace {

/*!
 * @brief termcap の描画と入力
 */
class CapTerminalOperations : public TerminalFrontendNoOperation {
public:
    void init(term_type &term) override
    {
        game_term_init_cap(&term);
    }

    void nuke(term_type &term) override
    {
        game_term_nuke_cap(&term);
    }

    int request(TerminalRequest tr, int value) override
    {
        return game_term_request_cap(tr, value);
    }

    void draw_cursor(int column, int row) override
    {
        game_term_curs_cap(column, row);
    }

    void wipe(int column, int row, int cell_count) override
    {
        game_term_wipe_cap(column, row, cell_count);
    }

    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override
    {
        game_term_text_cap(column, row, cell_count, color, text);
    }
};

}

/*!
 * @brief termcap の描画と入力を返す
 * @return この端末の実装
 */
std::shared_ptr<TerminalFrontendOperationsBase> cap_terminal_operations()
{
    static const auto operations = std::make_shared<CapTerminalOperations>();
    return operations;
}
