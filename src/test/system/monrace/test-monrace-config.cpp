/*!
 * @file test-monrace-config.cpp
 * @brief プレイヤーが変えたモンスターの表示シンボルのテスト
 *
 * 色と文字が別々に変わること、種族ごとに別のシンボルを持てること、
 * 表示の初期化で定義のシンボルに戻ることを検証する。
 */

#include "system/monrace/monrace-config.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "test/system/monrace-list-test-access.h"
#include "view/display-symbol.h"

#include <doctest/doctest.h>

TEST_CASE("MonraceConfig updates the color and the character separately")
{
    MonraceConfig config{ DisplaySymbol{ 4, 'D' } };

    config.update_color(9);
    CHECK_EQ(config.get_symbol().color, 9);
    CHECK_EQ(config.get_symbol().character, 'D');

    config.update_character('Z');
    CHECK_EQ(config.get_symbol().color, 9);
    CHECK_EQ(config.get_symbol().character, 'Z');

    config.set_symbol({ 1, '@' });
    CHECK_EQ(config.get_symbol(), DisplaySymbol{ 1, '@' });
}

TEST_CASE("MonraceConfigs keeps a symbol for each monster race")
{
    auto &configs = MonraceConfigs::get_instance();
    test::MonraceListTestAccess monraces_access;
    auto &monraces = MonraceList::get_instance();
    const auto dragon = static_cast<MonraceId>(1);
    const auto person = static_cast<MonraceId>(2);
    auto &dragon_race = monraces.emplace(dragon);
    auto &person_race = monraces.emplace(person);
    dragon_race.idx = dragon;
    person_race.idx = person;

    configs.get_config(dragon).set_symbol({ 12, 'D' });
    configs.get_config(person).set_symbol({ 5, 'p' });

    CHECK_EQ(configs.get_symbol(dragon), DisplaySymbol{ 12, 'D' });
    CHECK_EQ(configs.get_symbol(person), DisplaySymbol{ 5, 'p' });
}

TEST_CASE("MonraceConfigs::reset_from_definitions() copies the defined symbol")
{
    auto &configs = MonraceConfigs::get_instance();
    test::MonraceListTestAccess monraces;
    const auto monrace_id = static_cast<MonraceId>(1);
    auto &monrace = MonraceList::get_instance().emplace(monrace_id);
    monrace.idx = monrace_id;
    monrace.symbol_definition = { 4, 'D' };
    configs.get_config(monrace_id).set_symbol({ 9, 'Z' });

    configs.reset_from_definitions();

    CHECK_EQ(configs.get_symbol(monrace_id), DisplaySymbol{ 4, 'D' });
}
