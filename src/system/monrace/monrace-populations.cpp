/*!
 * @file monrace-populations.cpp
 * @brief モンスター種族の現在の存在数と所在階の一覧
 */

#include "system/monrace/monrace-populations.h"
#include "system/angband-exceptions.h"
#include "system/monrace/monrace-list.h"
#include "util/enum-converter.h"
#include <fmt/format.h>

MonracePopulations MonracePopulations::instance{};

MonracePopulations::~MonracePopulations() = default;

/*!
 * @brief 唯一の一覧を返す
 */
MonracePopulations &MonracePopulations::get_instance()
{
    return instance;
}

/*!
 * @brief 種族一覧にある各種族の存在数を 0 で作り直す
 */
void MonracePopulations::initialize()
{
    this->get_inner_container().clear();
    for (const auto &entry : MonraceList::get_instance()) {
        this->get_inner_container().try_emplace(entry.first);
    }
}

/*!
 * @brief 登録済みの種族IDの存在数が無ければ、0 で足す
 * @param monrace_id モンスター種族ID
 */
void MonracePopulations::ensure(MonraceId monrace_id)
{
    this->validate(monrace_id);
    this->get_inner_container().try_emplace(monrace_id);
}

/*!
 * @brief 種族IDの存在数を返す
 * @param monrace_id モンスター種族ID
 */
const MonracePopulation &MonracePopulations::get_population(MonraceId monrace_id) const
{
    this->validate(monrace_id);
    return this->get_inner_container().at(monrace_id);
}

/*!
 * @brief 種族IDの存在数を返す
 * @param monrace_id モンスター種族ID
 */
MonracePopulation &MonracePopulations::get_population(MonraceId monrace_id)
{
    this->validate(monrace_id);
    return this->get_inner_container().at(monrace_id);
}

/*!
 * @brief 現在フロアに存在している各種族の数を全て 0 にする
 */
void MonracePopulations::reset_current_numbers()
{
    // std::flat_map の反復子は、要素そのものではなく参照の組を一時オブジェクトで返す。
    for (auto &&entry : this->get_inner_container()) {
        entry.second.reset_current_numbers();
    }
}

/*!
 * @brief 種族IDを受け付けられるか確かめる
 * @param monrace_id モンスター種族ID
 * @details 負のIDと、種族一覧に無いIDは受け付けない。
 */
void MonracePopulations::validate(MonraceId monrace_id) const
{
    const auto index = enum2i(monrace_id);
    if ((index < 0) || !MonraceList::get_instance().contains(monrace_id)) {
        THROW_EXCEPTION(std::runtime_error, fmt::format("Invalid monster race ID: {}", index));
    }
}
