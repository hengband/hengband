/*!
 * @file scene-monster-rank.cpp
 * @brief モンスターBGMの優先順を比べるクラスの実装
 */

#include "main/scene-monster-rank.h"

/*!
 * @brief 比較に使う五つの値を覚える
 * @param is_unique ユニークならば true
 * @param is_shadower あやしい影ならば true
 * @param has_been_killed 撃破済みならば true
 * @param level 見かけの種族レベル
 * @param apparent_monrace_id 見かけの種族ID
 */
MonsterSceneRank::MonsterSceneRank(bool is_unique, bool is_shadower, bool has_been_killed, int level, MonraceId apparent_monrace_id)
    : is_unique(is_unique)
    , is_shadower(is_shadower)
    , has_been_killed(has_been_killed)
    , level(level)
    , apparent_monrace_id(apparent_monrace_id)
{
}

/*!
 * @brief この候補が現対象より優先かを返す
 * @param current 今の対象
 * @return 候補を先にするならば true
 * @details ユニーク、あやしい影、未撃破、レベル、見かけの種族IDの順で比べる。
 */
bool MonsterSceneRank::outranks(const MonsterSceneRank &current) const
{
    // FIXME 視界内モンスターリストの比較関数と同じ処理
    if (this->is_unique != current.is_unique) {
        return this->is_unique;
    }

    if (this->is_shadower != current.is_shadower) {
        return this->is_shadower;
    }

    if (this->has_been_killed != current.has_been_killed) {
        return !this->has_been_killed;
    }

    if (this->has_been_killed && current.has_been_killed && (this->level != current.level)) {
        return this->level > current.level;
    }

    return this->apparent_monrace_id > current.apparent_monrace_id;
}
