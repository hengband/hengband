/*!
 * @file scene-monster-target.cpp
 * @brief モンスターBGMの対象を覚えるクラスの実装
 */

#include "main/scene-monster-target.h"
#include "system/monrace/monrace-definition.h"

SceneMonsterTarget SceneMonsterTarget::instance{};

/*!
 * @brief 対象を破棄する
 * @details 見かけの種族は shared_ptr なので、定義が見えるこの翻訳単位で破棄する。
 */
SceneMonsterTarget::~SceneMonsterTarget() = default;

/*!
 * @brief 唯一のインスタンスを返す
 * @return モンスターBGMの対象
 */
SceneMonsterTarget &SceneMonsterTarget::get_instance()
{
    return instance;
}

/*!
 * @brief 対象を空にする
 */
void SceneMonsterTarget::clear()
{
    this->apparent_monrace.reset();
    this->target_index = 0;
    this->last_seen_turns = 0;
}

/*!
 * @brief 対象がいるかを返す
 * @return 見かけの種族を覚えているならば true
 */
bool SceneMonsterTarget::has_target() const
{
    return this->apparent_monrace != nullptr;
}

/*!
 * @brief 候補が今の対象と同じ個体かを返す
 * @param candidate_index 候補のフロア内インデックス
 * @return 対象がいて、インデックスが一致するならば true
 */
bool SceneMonsterTarget::matches(int candidate_index) const
{
    return this->has_target() && (this->target_index == candidate_index);
}

/*!
 * @brief 同じ個体を再び見たターンを覚える
 * @param turn 今のゲームターン
 */
void SceneMonsterTarget::note_seen(int turn)
{
    this->last_seen_turns = turn;
}

/*!
 * @brief 候補を新しい対象にする
 * @param candidate_index 候補のフロア内インデックス
 * @param candidate_race 候補の見かけの種族
 * @param turn 今のゲームターン
 */
void SceneMonsterTarget::adopt(int candidate_index, std::shared_ptr<const MonraceDefinition> candidate_race, int turn)
{
    this->target_index = static_cast<int16_t>(candidate_index);
    this->apparent_monrace = std::move(candidate_race);
    this->last_seen_turns = turn;
}

/*!
 * @brief 最後に見てから対象を外すターン数を過ぎたかを返す
 * @param turn 今のゲームターン
 * @return 最後に見たターンから FORGET_AFTER_TURNS 以上経っていれば true
 */
bool SceneMonsterTarget::unseen_long_enough(int turn) const
{
    return turn - this->last_seen_turns >= FORGET_AFTER_TURNS;
}

/*!
 * @brief 覚えている見かけの種族と今の見かけが違うかを返す
 * @param current_race 今の見かけの種族
 * @return 別の種族ならば true
 */
bool SceneMonsterTarget::appearance_differs(const std::shared_ptr<const MonraceDefinition> &current_race) const
{
    return current_race != this->apparent_monrace;
}

/*!
 * @brief 対象のフロア内インデックスを返す
 * @return 覚えているインデックス
 * @details 対象がいるときに、フロアのモンスター一覧を引くために使う。
 */
int SceneMonsterTarget::monster_index() const
{
    return this->target_index;
}

/*!
 * @brief 見かけの種族がユニークかを返す
 * @return ユニークならば true
 */
bool SceneMonsterTarget::is_apparent_unique() const
{
    return this->apparent_monrace->kind_flags.has(MonsterKindType::UNIQUE);
}

/*!
 * @brief 見かけの種族レベルが指定以上かを返す
 * @param level 比べるレベル
 * @return 見かけのレベルが level 以上ならば true
 */
bool SceneMonsterTarget::apparent_level_reaches(int level) const
{
    return this->apparent_monrace->level >= level;
}
