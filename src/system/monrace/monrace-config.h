/*!
 * @file monrace-config.h
 * @brief プレイヤーが変えたモンスター種族の表示シンボル
 */

#pragma once

#include "view/display-symbol.h"

class MonraceConfig {
public:
    MonraceConfig() = default;
    explicit MonraceConfig(const DisplaySymbol &symbol);
    MonraceConfig(const MonraceConfig &) = delete;
    MonraceConfig &operator=(const MonraceConfig &) = delete;
    MonraceConfig(MonraceConfig &&) = default;
    // std::flat_map が要素をずらすので、ムーブ代入できる必要がある。
    MonraceConfig &operator=(MonraceConfig &&) = default;

    DisplaySymbol &get_symbol();
    const DisplaySymbol &get_symbol() const;
    void set_symbol(const DisplaySymbol &display_symbol);
    void update_character(char character);
    void update_color(uint8_t color);

private:
    DisplaySymbol symbol{};
};
