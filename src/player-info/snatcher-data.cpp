/*!
 * @file snatcher-data.cpp
 * @date 2026/12/20
 * @brief 憑依術師が現在憑依している身体 (モンスター種族) のデータの実装
 */

#include "player-info/snatcher-data.h"
#include "system/monrace/monrace-list.h"
#include "util/enum-converter.h"

/*!
 * @brief 初期の身体 (見習戦士) で初期化する
 */
SnatcherData::SnatcherData()
    : monrace_id(get_first_monrace_id())
{
}

/*!
 * @brief 現在の身体のモンスター種族IDを返す (セーブ用)
 */
MonraceId SnatcherData::get_monrace_id() const
{
    return this->monrace_id;
}

/*!
 * @brief 現在の身体のモンスター種族を返す
 */
const MonraceDefinition &SnatcherData::get_monrace() const
{
    return MonraceList::get_instance().get_monrace(this->monrace_id);
}

/*!
 * @brief 身体を、指定したモンスター種族に変える
 * @param new_monrace_id 新しい身体のモンスター種族ID
 * @return 変更できたら true。種族定義に登録されていないIDなら、身体を初期の身体に戻して false
 */
bool SnatcherData::change_monrace(MonraceId new_monrace_id)
{
    const auto &monraces = MonraceList::get_instance();
    if (!MonraceList::is_valid(new_monrace_id) || !monraces.contains(new_monrace_id)) {
        this->reset_monrace();
        return false;
    }

    this->monrace_id = new_monrace_id;
    return true;
}

/*!
 * @brief 身体を初期の身体 (見習戦士) に戻す
 */
void SnatcherData::reset_monrace()
{
    this->monrace_id = get_first_monrace_id();
}

/*!
 * @brief 初期の身体 (見習戦士) のモンスター種族IDを返す
 */
MonraceId SnatcherData::get_first_monrace_id()
{
    return i2enum<MonraceId>(FIRST_MONRACE_ID);
}
