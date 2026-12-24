#include "spell/magic-type.h"

/*!
 * @brief 習得できる魔法かどうか
 * @return 習得レベルが定まっていれば true
 */
bool magic_type::is_learnable() const
{
    return this->slevel.has_value();
}

/*!
 * @brief 指定のレベルで習得できる魔法かどうか
 * @param player_level プレイヤーのレベル
 * @return 習得できる魔法で、習得レベルが player_level 以下なら true
 */
bool magic_type::can_learn_at(int player_level) const
{
    return this->slevel && (*this->slevel <= player_level);
}

/*!
 * @brief 習得レベルを得る
 * @return 習得レベル
 * @details 習得できる魔法でだけ呼ぶ。習得できない魔法で呼ぶと tl::bad_optional_access を投げる。
 */
int magic_type::get_learn_level() const
{
    return this->slevel.value();
}

/*!
 * @brief 習得レベルを設定する (習得できる魔法にする)
 * @param learn_level 習得レベル
 */
void magic_type::set_learn_level(int learn_level)
{
    this->slevel = learn_level;
}
