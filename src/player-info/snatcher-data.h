/*!
 * @file snatcher-data.h
 * @date 2026/12/20
 * @brief 憑依術師の職業固有データ
 */

#pragma once

enum class MonraceId : short;
class MonraceDefinition;

/*!
 * @brief 憑依術師が現在憑依している身体 (モンスター種族) を保持する
 * @details 身体は常に、種族定義に登録済みのモンスター種族である。未登録のIDは受け付けず、初期の身体に戻す。
 */
class SnatcherData {
public:
    SnatcherData();

    MonraceId get_monrace_id() const;
    const MonraceDefinition &get_monrace() const;
    bool change_monrace(MonraceId new_monrace_id);
    void reset_monrace();

    static MonraceId get_first_monrace_id();

private:
    static constexpr auto FIRST_MONRACE_ID = 43; //!< 見習戦士

    MonraceId monrace_id;
};
