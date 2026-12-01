/*!
 * @file lore-output-factory.h
 * @brief モンスターの思い出の文章の出力先を作る
 */

#pragma once

#include "lore/lore-output.h"
#include <iosfwd>
#include <memory>
#include <string>

class LoreOutputFactory {
public:
    LoreOutputFactory() = delete;

    static std::unique_ptr<LoreOutputBase> create_screen();
    static std::unique_ptr<LoreOutputBase> create_text(std::string &text);
    static std::unique_ptr<LoreOutputBase> create_spoiler(std::ostream &os);
};
