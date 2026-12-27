/*!
 * @file player-level.cpp
 * @brief プレイヤーの今のレベルと到達した最大レベルの実装
 */

#include "system/player/player-level.h"
#include "locale/language-switcher.h"
#include "system/angband-exceptions.h"

namespace {

/*!
 * @brief 0 以下のレベルを拒否する
 * @param level 書き込もうとしているレベル
 */
void reject_non_positive_level(int level)
{
    if (level >= 1) {
        return;
    }

    THROW_EXCEPTION(SaveDataNotSupportedException, _("プレイヤーレベルが 0 以下です。", "The player level is less than 1."));
}

}

PlayerLevel PlayerLevel::instance{};

/*!
 * @brief 唯一のインスタンスを返す
 * @return プレイヤーレベルのシングルトン
 */
PlayerLevel &PlayerLevel::get_instance()
{
    return instance;
}

/*!
 * @brief 今のレベルを返す
 * @return 今のレベル
 */
int PlayerLevel::current() const
{
    return this->current_level;
}

/*!
 * @brief 到達した最大レベルを返す
 * @return 到達した最大レベル
 */
int PlayerLevel::max_level() const
{
    return this->reached_max_level;
}

/*!
 * @brief 経験値を吸われて、今のレベルが到達した最大より低いかを返す
 * @return 今のレベルが到達した最大より低いならば true
 */
bool PlayerLevel::is_drained() const
{
    return this->current_level < this->reached_max_level;
}

/*!
 * @brief 青魔法でモンスター魔法を使うときの換算レベルを返す
 * @return 今のレベルから換算したレベル
 * @details 今のレベルに 40 を足した値を二乗し、1550 を引いて 130 で割る。
 */
int PlayerLevel::pseudo_monster_level() const
{
    const auto monster_level = this->current_level + 40;
    return (monster_level * monster_level - 1550) / 130;
}

/*!
 * @brief 今のレベルと到達した最大レベルを 1 に戻す
 * @details レベルアップの処理は通さない。
 */
void PlayerLevel::reset()
{
    this->current_level = 1;
    this->reached_max_level = 1;
}

/*!
 * @brief 今のレベルを、レベルアップの処理なしで書く
 * @param level セーブなどから読んだ今のレベル
 */
void PlayerLevel::assign_current(int level)
{
    reject_non_positive_level(level);
    this->current_level = level;
}

/*!
 * @brief 到達した最大レベルを、レベルアップの処理なしで書く
 * @param level セーブなどから読んだ到達した最大レベル
 */
void PlayerLevel::assign_max_level(int level)
{
    reject_non_positive_level(level);
    this->reached_max_level = level;
}

/*!
 * @brief 到達した最大が今のレベルより低いとき、最大を今に揃える
 * @details 報酬や能力値上昇はしない。
 */
void PlayerLevel::raise_max_level_to_current()
{
    if (this->reached_max_level >= this->current_level) {
        return;
    }

    this->reached_max_level = this->current_level;
}

/*!
 * @brief 今のレベルを 1 下げる
 * @details 到達した最大レベルは変えない。今が 1 のときは何も書かずに失敗する。
 */
void PlayerLevel::down()
{
    if (this->current_level <= 1) {
        THROW_EXCEPTION(std::logic_error, _("今のレベルが 1 のときに down() は呼べない。", "down() cannot be called when the current level is 1."));
    }

    this->current_level--;
}

/*!
 * @brief 今のレベルを 1 上げる
 * @return 到達した最大を更新したならば true
 */
bool PlayerLevel::up()
{
    this->current_level++;
    if (this->current_level <= this->reached_max_level) {
        return false;
    }

    this->reached_max_level = this->current_level;
    return true;
}

/*!
 * @brief 今のレベルを到達した最大レベルへ戻す
 * @details 歓迎メッセージや能力値上昇は通さない。
 */
void PlayerLevel::restore_current_to_max_level()
{
    this->current_level = this->reached_max_level;
}

/*!
 * @brief 二つのレベルを差し替える
 * @param current_level 一時的な今のレベル
 * @param max_level 一時的な到達した最大レベル
 */
ScopedLevels::ScopedLevels(int current_level, int max_level)
{
    reject_non_positive_level(current_level);
    reject_non_positive_level(max_level);
    auto &pl = PlayerLevel::get_instance();
    this->saved_current = pl.current();
    this->saved_max = pl.max_level();
    pl.assign_current(current_level);
    pl.assign_max_level(max_level);
}

/*!
 * @brief 差し替える前の二つのレベルへ戻す
 */
ScopedLevels::~ScopedLevels()
{
    auto &pl = PlayerLevel::get_instance();
    pl.assign_current(this->saved_current);
    pl.assign_max_level(this->saved_max);
}
