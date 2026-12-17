/*!
 * @file monrace-config.cpp
 * @brief プレイヤーが変えたモンスター種族の表示シンボル
 */

#include "system/monrace/monrace-config.h"

MonraceConfig::MonraceConfig(const DisplaySymbol &symbol)
    : symbol(symbol)
{
}

/*!
 * @brief 表示シンボルを返す
 */
DisplaySymbol &MonraceConfig::get_symbol()
{
    return this->symbol;
}

/*!
 * @brief 表示シンボルを返す
 */
const DisplaySymbol &MonraceConfig::get_symbol() const
{
    return this->symbol;
}

/*!
 * @brief 表示シンボルを置き換える
 * @param display_symbol 新しいシンボル
 */
void MonraceConfig::set_symbol(const DisplaySymbol &display_symbol)
{
    this->symbol = display_symbol;
}

/*!
 * @brief 文字だけを変える
 * @param character 新しい文字
 */
void MonraceConfig::update_character(char character)
{
    this->symbol.character = character;
}

/*!
 * @brief 色だけを変える
 * @param color 新しい色
 */
void MonraceConfig::update_color(uint8_t color)
{
    this->symbol.color = color;
}
