/*!
 * @file main-win-terminal-operations.cpp
 * @brief Windows の描画と入力の実装
 * @details 描画関数は大域のままにして、この型が転送するだけにする。
 */

#include "main-win/main-win-terminal-operations.h"
#include "main-win/main-win-term-hook.h"
#include "main-win/main-win-term.h"
#include "system/h-type.h"
#include "term/terminal-request.h"

errr term_user_win(int code);
errr term_request_win(TerminalRequest tr, int value);

namespace {

/*!
 * @brief Windows の描画と入力
 */
class WindowsTerminalOperations : public TerminalFrontendNoOperation {
public:
    void user(int code) override
    {
        term_user_win(code);
    }

    int request(TerminalRequest tr, int value) override
    {
        return term_request_win(tr, value);
    }

    void draw_cursor(int column, int row) override
    {
        term_curs_win(column, row);
    }

    void draw_big_cursor(int column, int row) override
    {
        term_bigcurs_win(column, row);
    }

    void wipe(int column, int row, int cell_count) override
    {
        term_wipe_win(column, row, cell_count);
    }

    /*!
     * @brief 文章を描く
     * @param column 桁
     * @param row 行
     * @param cell_count マス数
     * @param color 色
     * @param text 文章。終端より前の NUL を含められる
     * @details 切り方は TermTextSpan が行う。日本語版は最初の NUL まで、英語版はマス数ぶん。
     */
    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override
    {
        const TermTextSpan span(text, cell_count);
        term_text_win(column, row, cell_count, color, span.view());
    }

    void draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
        const std::vector<uint8_t> &background_attributes, std::string_view background_characters) override
    {
        term_pict_win(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
    }
};

}

/*!
 * @brief Windows の描画と入力を返す
 * @return 全端末で共有する実装
 */
std::shared_ptr<TerminalFrontendOperationsBase> windows_terminal_operations()
{
    static const auto operations = std::make_shared<WindowsTerminalOperations>();
    return operations;
}
