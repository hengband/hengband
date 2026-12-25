/*!
 * @file x11-terminal-operations.h
 * @brief X11 の描画と入力
 * @details 描画メソッドの定義は main-x11.cpp にある。タイルの種類だけは、このヘッダで端末ごとに覚える。
 */

#pragma once

#include "main-unix/x11-settings.h"
#include "system/gamevalue.h"
#include "term/terminal-frontend-operations-base.h"
#include <array>
#include <cstddef>
#include <memory>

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

    /*!
     * @brief この端末が描くタイルの種類を覚える
     * @param graphics タイルの種類
     */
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

    void nuke(term_type &term) override;
    int request(TerminalRequest tr, int value) override;
    void draw_cursor(int column, int row) override;
    void draw_big_cursor(int column, int row) override;
    void wipe(int column, int row, int cell_count) override;
    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override;
    void draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
        const std::vector<uint8_t> &background_attributes, std::string_view background_characters) override;

private:
    PictKind pict_kind = PictKind::NONE;
};

inline std::array<std::shared_ptr<X11TerminalOperations>, MAX_TERM_DATA> x11_operations = [] {
    std::array<std::shared_ptr<X11TerminalOperations>, MAX_TERM_DATA> operations{};
    for (auto &operation : operations) {
        operation = std::make_shared<X11TerminalOperations>();
    }
    return operations;
}();

/*!
 * @brief 番号のターミナルが使う X11 の描画と入力を返す
 * @param index ターミナルの番号
 * @return その番号の実装
 */
inline std::shared_ptr<TerminalFrontendOperationsBase> x11_terminal_operations(int index)
{
    return x11_operations[static_cast<size_t>(index)];
}

/*!
 * @brief 番号のターミナルが描くタイルの種類を覚える
 * @param index ターミナルの番号
 * @param graphics タイルの種類
 */
inline void x11_terminal_set_graphics(int index, X11Graphics graphics)
{
    x11_operations[static_cast<size_t>(index)]->set_graphics(graphics);
}
