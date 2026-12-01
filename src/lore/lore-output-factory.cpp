#include "lore/lore-output-factory.h"
#include "term/screen-processor.h"
#include "wizard/spoiler-util.h"
#include <ostream>

namespace {
//! 画面の今のカーソルの位置から、折り返しながら書く
class ScreenLoreOutput : public LoreOutputBase {
private:
    void do_write(TERM_COLOR color, std::string_view str) override
    {
        c_roff(color, str);
    }
};

//! 色を捨てて文字列の後ろに足していく
class TextLoreOutput : public LoreOutputBase {
public:
    explicit TextLoreOutput(std::string &text)
        : text(text)
    {
    }

    TextLoreOutput(const TextLoreOutput &) = delete;
    TextLoreOutput &operator=(const TextLoreOutput &) = delete;
    TextLoreOutput(TextLoreOutput &&) = delete;
    TextLoreOutput &operator=(TextLoreOutput &&) = delete;

private:
    std::string &text;

    void do_write(TERM_COLOR, std::string_view str) override
    {
        this->text.append(str);
    }
};

//! 色を捨ててスポイラーの折り返しの規則で書き出す
class SpoilerLoreOutput : public LoreOutputBase {
public:
    explicit SpoilerLoreOutput(std::ostream &os)
        : os(os)
    {
    }

    SpoilerLoreOutput(const SpoilerLoreOutput &) = delete;
    SpoilerLoreOutput &operator=(const SpoilerLoreOutput &) = delete;
    SpoilerLoreOutput(SpoilerLoreOutput &&) = delete;
    SpoilerLoreOutput &operator=(SpoilerLoreOutput &&) = delete;

private:
    std::ostream &os;

    void do_write(TERM_COLOR, std::string_view str) override
    {
        spoil_out(this->os, str);
    }
};
}

/*!
 * @brief 画面に書く出力先を作る
 * @return 出力先
 */
std::unique_ptr<LoreOutputBase> LoreOutputFactory::create_screen()
{
    return std::make_unique<ScreenLoreOutput>();
}

/*!
 * @brief 文字列に足していく出力先を作る
 * @param text 書き足す文字列 (出力先より長く生きること)
 * @return 出力先
 */
std::unique_ptr<LoreOutputBase> LoreOutputFactory::create_text(std::string &text)
{
    return std::make_unique<TextLoreOutput>(text);
}

/*!
 * @brief スポイラーのファイルに書き出す出力先を作る
 * @param os 書き出すストリーム (出力先より長く生きること)
 * @return 出力先
 */
std::unique_ptr<LoreOutputBase> LoreOutputFactory::create_spoiler(std::ostream &os)
{
    return std::make_unique<SpoilerLoreOutput>(os);
}
