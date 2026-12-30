/*!
 * @file scene-monster-target.h
 * @brief モンスターBGMの対象を覚えるクラス
 * @details 誰を対象にするかだけを持つ。曲の優先順と、再生を止める制限時間は持たない。
 */

#pragma once

#include <cstdint>
#include <memory>

class MonraceDefinition;

/*!
 * @brief モンスターBGMの対象
 * @details 取得は get_instance() だけである。フロア内のインデックス、見かけの種族、最後に見たゲームターンを覚える。
 */
class SceneMonsterTarget {
public:
    SceneMonsterTarget(const SceneMonsterTarget &) = delete;
    SceneMonsterTarget(SceneMonsterTarget &&) = delete;
    SceneMonsterTarget &operator=(const SceneMonsterTarget &) = delete;
    SceneMonsterTarget &operator=(SceneMonsterTarget &&) = delete;
    ~SceneMonsterTarget();

    static SceneMonsterTarget &get_instance();

    void clear();
    bool has_target() const;
    bool matches(int candidate_index) const;
    void note_seen(int turn);
    void adopt(int candidate_index, std::shared_ptr<const MonraceDefinition> candidate_race, int turn);
    bool unseen_long_enough(int turn) const;
    bool appearance_differs(const std::shared_ptr<const MonraceDefinition> &current_race) const;
    int monster_index() const;
    bool is_apparent_unique() const;
    bool apparent_level_reaches(int level) const;

private:
    SceneMonsterTarget() = default;

    static SceneMonsterTarget instance;
    static constexpr int FORGET_AFTER_TURNS = 200;

    std::shared_ptr<const MonraceDefinition> apparent_monrace;
    int16_t target_index = 0;
    int last_seen_turns = 0;
};
