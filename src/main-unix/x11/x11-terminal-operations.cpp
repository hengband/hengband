/*!
 * @file x11-terminal-operations.cpp
 * @brief X11 の描画と入力の実装
 * @details タイルの種類は端末ごとにこの型が覚える。term_data には足さない。
 */

#include "main-unix/x11/x11-terminal-operations.h"
#include "system/gamevalue.h"
#include "system/h-type.h"
#include "term/terminal-request.h"
#include "term/z-term.h"
#include <array>
#include <cstddef>
#include <vector>

void game_term_nuke_x11(term_type *term);
errr game_term_request_x11(TerminalRequest tr, int value);
errr game_term_curs_x11(int column, int row);
errr game_term_bigcurs_x11(int column, int row);
errr game_term_wipe_x11(int column, int row, int cell_count);
errr game_term_text_x11(TERM_LEN column, TERM_LEN row, int cell_count, TERM_COLOR color, std::string_view text);
errr game_term_pict_x11(TERM_LEN column, TERM_LEN row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters, const std::vector<uint8_t> &background_attributes, std::string_view background_characters);
errr game_term_pict_original32_x11(TERM_LEN column, TERM_LEN row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters, const std::vector<uint8_t> &background_attributes, std::string_view background_characters);

namespace {

/*!
 * @brief X11 の描画と入力
 */
class X11TerminalOperations : public TerminalFrontendNoOperation {
public:
    enum class PictKind {
        NONE,
        TILE,
        ORIGINAL32,
    };

    void set_graphics(X11Graphics graphics)
    {
        switch (graphics) {
        case X11Graphics::NONE:
            this->pict_kind = PictKind::NONE;
            break;
        case X11Graphics::ORIGINAL:
        case X11Graphics::ADAM_BOLT:
            this->pict_kind = PictKind::TILE;
            break;
        case X11Graphics::ORIGINAL_TERRAIN:
#ifdef HAVE_LIBPNG
            this->pict_kind = PictKind::ORIGINAL32;
#endif
            break;
        }
    }

    void nuke(term_type &term) override
    {
        game_term_nuke_x11(&term);
    }

    int request(TerminalRequest tr, int value) override
    {
        return game_term_request_x11(tr, value);
    }

    void draw_cursor(int column, int row) override
    {
        game_term_curs_x11(column, row);
    }

    void draw_big_cursor(int column, int row) override
    {
        game_term_bigcurs_x11(column, row);
    }

    void wipe(int column, int row, int cell_count) override
    {
        game_term_wipe_x11(column, row, cell_count);
    }

    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override
    {
        game_term_text_x11(column, row, cell_count, color, text);
    }

    void draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
        const std::vector<uint8_t> &background_attributes, std::string_view background_characters) override
    {
        switch (this->pict_kind) {
        case PictKind::TILE:
            game_term_pict_x11(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
            return;
        case PictKind::ORIGINAL32:
            game_term_pict_original32_x11(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
            return;
        case PictKind::NONE:
            return;
        }
    }

private:
    PictKind pict_kind = PictKind::NONE;
};

std::array<std::shared_ptr<X11TerminalOperations>, MAX_TERM_DATA> x11_operations = [] {
    std::array<std::shared_ptr<X11TerminalOperations>, MAX_TERM_DATA> operations{};
    for (auto &operation : operations) {
        operation = std::make_shared<X11TerminalOperations>();
    }
    return operations;
}();

}

/*!
 * @brief 番号のターミナルが使う X11 の描画と入力を返す
 * @param index ターミナルの番号
 * @return その番号の実装
 */
std::shared_ptr<TerminalFrontendOperationsBase> x11_terminal_operations(int index)
{
    return x11_operations[static_cast<size_t>(index)];
}

/*!
 * @brief 番号のターミナルが描くタイルの種類を覚える
 * @param index ターミナルの番号
 * @param graphics タイルの種類
 */
void x11_terminal_set_graphics(int index, X11Graphics graphics)
{
    x11_operations[static_cast<size_t>(index)]->set_graphics(graphics);
}
