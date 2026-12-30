/*!
 * @file scene-monster-rank.h
 * @brief モンスターBGMの優先順を比べるクラス
 */

#pragma once

enum class MonraceId : short;

/*!
 * @brief モンスターBGMで候補を比べる材料
 * @details ユニーク、あやしい影、撃破済みか、レベル、見かけの種族IDを覚える。フロアは持たない。
 */
class MonsterSceneRank {
public:
    MonsterSceneRank(bool is_unique, bool is_shadower, bool has_been_killed, int level, MonraceId apparent_monrace_id);

    bool outranks(const MonsterSceneRank &current) const;

private:
    bool is_unique;
    bool is_shadower;
    bool has_been_killed;
    int level;
    MonraceId apparent_monrace_id;
};
