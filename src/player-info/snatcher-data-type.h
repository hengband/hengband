#pragma once

/*!
 * @file snatcher-data-type.h
 * @brief 憑依術師の職業固有データ
 */

enum class MonraceId : short;

/*! 見習戦士: 憑依術師が最初に持つ身体のモンスター種族ID */
constexpr auto SNATCHER_FIRST_MONRACE_ID = 43;

/*!
 * @brief 憑依術師が現在憑依している身体 (モンスター種族) を保持する
 */
class SnatcherData {
public:
    SnatcherData() = default;
    MonraceId monrace_id{ static_cast<MonraceId>(SNATCHER_FIRST_MONRACE_ID) }; //!< 現在の身体のモンスター種族ID
};
