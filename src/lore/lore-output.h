/*!
 * @file lore-output.h
 * @brief モンスターの思い出の文章の出力先
 */

#pragma once

#include "system/h-type.h"
#include "term/term-color-types.h"
#include <string_view>

/*!
 * @brief モンスターの思い出の文章の出力先の基底クラス
 * @details 画面・スポイラー・文字列などの出力先ごとに派生クラスを作り、do_write() で書き方を決める。
 * 作るのは LoreOutputFactory で行う。
 */
class LoreOutputBase {
public:
    virtual ~LoreOutputBase() = default;

    void write(TERM_COLOR color, std::string_view str)
    {
        this->do_write(color, str);
    }

    //! 白で書く
    void write(std::string_view str)
    {
        this->do_write(TERM_WHITE, str);
    }

protected:
    LoreOutputBase() = default;

private:
    virtual void do_write(TERM_COLOR color, std::string_view str) = 0;
};
