/*!
 * @file gcu-terminal-operations.cpp
 * @brief GCU の描画と入力の実装
 */

#include "main-unix/gcu/gcu-terminal-operations.h"
#include "system/h-type.h"
#include "term/terminal-request.h"
#include "term/z-term.h"

void game_term_init_gcu(term_type *term);
void game_term_nuke_gcu(term_type *term);
errr game_term_request_gcu(TerminalRequest tr, int value);
errr game_term_curs_gcu(int column, int row);
errr game_term_wipe_gcu(int column, int row, int cell_count);
errr game_term_text_gcu(int column, int row, int cell_count, byte color, std::string_view text);

namespace {

/*!
 * @brief GCU の描画と入力
 */
class GcuTerminalOperations : public TerminalFrontendNoOperation {
public:
    void init(term_type &term) override
    {
        game_term_init_gcu(&term);
    }

    void nuke(term_type &term) override
    {
        game_term_nuke_gcu(&term);
    }

    int request(TerminalRequest tr, int value) override
    {
        return game_term_request_gcu(tr, value);
    }

    void draw_cursor(int column, int row) override
    {
        game_term_curs_gcu(column, row);
    }

    void wipe(int column, int row, int cell_count) override
    {
        game_term_wipe_gcu(column, row, cell_count);
    }

    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override
    {
        game_term_text_gcu(column, row, cell_count, color, text);
    }
};

}

/*!
 * @brief GCU の描画と入力を返す
 * @return 全端末で共有する実装
 */
std::shared_ptr<TerminalFrontendOperationsBase> gcu_terminal_operations()
{
    static const auto operations = std::make_shared<GcuTerminalOperations>();
    return operations;
}
