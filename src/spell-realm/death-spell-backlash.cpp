/*!
 * @file death-spell-backlash.cpp
 * @brief 暗黒の呪文に失敗したときの逆流の実装
 */

#include "spell-realm/death-spell-backlash.h"
#include "player-ability/player-ability-types.h"
#include "player/eldritch-horror.h"
#include "player/player-damage.h"
#include "player/player-status-flags.h"
#include "status/bad-status-setter.h"
#include "status/base-status.h"
#include "status/experience.h"
#include "system/player-type-definition.h"
#include "term/z-rand.h"
#include "view/display-messages.h"

namespace {
//! ダメージのダイスの面数。個数は巻の番号と同じ
constexpr auto DAMAGE_DICE_SIDES = 6;

//! 混乱を受け、経験値を失うことがある最初の巻 (2 冊目)
constexpr auto SECOND_BOOK_INDEX = 1;

//! 耐久力が下がることがあり、経験値を失いやすくなる最初の巻 (3 冊目)
constexpr auto THIRD_BOOK_INDEX = 2;

//! 正気を失うことがある巻 (4 冊目)
constexpr auto FOURTH_BOOK_INDEX = 3;

//! 正気を失う割合の分母
constexpr auto SANITY_BLAST_ODDS = 2;

//! 2 冊目で経験値を失う割合の分母
constexpr auto EXP_LOSS_ODDS_LIGHT = 6;

//! 3 冊目からの、経験値を失う割合の分母
constexpr auto EXP_LOSS_ODDS_HEAVY = 3;

//! 失う経験値の、呪文の番号 1 つあたりの量
constexpr auto EXP_LOSS_PER_SPELL_ID = 250;

//! 耐久力が下がる割合の分母
constexpr auto CONSTITUTION_LOSS_ODDS = 6;

//! 恐怖と混乱の長さの固定分 (悪霊召喚で悪い目が出たときと同じ長さにする)
constexpr auto BAD_STATUS_BASE_TURNS = 4;

//! 恐怖と混乱の長さの乱数分
constexpr auto BAD_STATUS_RANDOM_TURNS = 4;
}

/*!
 * @brief どの呪文に失敗したかを覚える
 * @param book_index 魔法書の巻 (1 冊目が 0)
 * @param spell_id 領域の中の呪文の通し番号
 */
DeathSpellBacklash::DeathSpellBacklash(int book_index, int spell_id)
    : book_index(book_index)
    , spell_id(spell_id)
{
}

/*!
 * @brief ダメージの代わりに正気を失うことがあるかを返す
 * @return 4 冊目の呪文なら true
 */
bool DeathSpellBacklash::can_blast_sanity() const
{
    return this->book_index >= FOURTH_BOOK_INDEX;
}

/*!
 * @brief 逆流で受けるダメージのダイスを返す
 * @return 巻の番号と同じ個数の d6
 */
Dice DeathSpellBacklash::get_damage_dice() const
{
    return Dice(this->book_index + 1, DAMAGE_DICE_SIDES);
}

/*!
 * @brief 恐怖に加えて混乱も受けるかを返す
 * @return 2 冊目からの呪文なら true
 */
bool DeathSpellBacklash::causes_confusion() const
{
    return this->book_index >= SECOND_BOOK_INDEX;
}

/*!
 * @brief 経験値を失う割合の分母を返す
 * @return 1 冊目の呪文は経験値を失わないので tl::nullopt。2 冊目は 6、3 冊目からは 3
 */
tl::optional<int> DeathSpellBacklash::get_exp_loss_odds() const
{
    if (this->book_index < SECOND_BOOK_INDEX) {
        return tl::nullopt;
    }

    return this->book_index < THIRD_BOOK_INDEX ? EXP_LOSS_ODDS_LIGHT : EXP_LOSS_ODDS_HEAVY;
}

/*!
 * @brief 失う経験値の量を返す
 * @return 呪文の番号に比例する量
 */
int DeathSpellBacklash::get_exp_loss() const
{
    return this->spell_id * EXP_LOSS_PER_SPELL_ID;
}

/*!
 * @brief 耐久力が下がることがあるかを返す
 * @return 3 冊目からの呪文なら true
 */
bool DeathSpellBacklash::can_lower_constitution() const
{
    return this->book_index >= THIRD_BOOK_INDEX;
}

/*!
 * @brief 逆流の害をプレイヤーに与える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 4 冊目の呪文は 1/2 で正気を失い、そのときはほかの害を受けない。
 * それ以外は、耐性でも無敵でも減らないダメージを受け、生きていれば状態異常と、経験値と耐久力の害が続く
 */
void DeathSpellBacklash::inflict(PlayerType *player_ptr) const
{
    if (this->can_blast_sanity() && one_in_(SANITY_BLAST_ODDS)) {
        sanity_blast(player_ptr, tl::nullopt, true);
        return;
    }

    msg_print(_("痛い！", "It hurts!"));
    const auto damage = this->get_damage_dice().roll();
    take_hit(player_ptr, DAMAGE_LOSELIFE, damage, _("暗黒魔法の逆流", "a miscast Death spell"));
    if (player_ptr->is_dead) {
        return;
    }

    this->inflict_bad_status(player_ptr);
    this->drain(player_ptr);
}

/*!
 * @brief 恐怖と混乱を与える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 恐怖はどの巻でも受け、混乱は 2 冊目から受ける。それぞれの耐性があれば受けない
 */
void DeathSpellBacklash::inflict_bad_status(PlayerType *player_ptr) const
{
    BadStatusSetter bss(player_ptr);
    if (!has_resist_fear(player_ptr)) {
        (void)bss.mod_fear(BAD_STATUS_BASE_TURNS + randint1(BAD_STATUS_RANDOM_TURNS));
    }

    if (this->causes_confusion() && !has_resist_conf(player_ptr)) {
        (void)bss.mod_confusion(BAD_STATUS_BASE_TURNS + randint1(BAD_STATUS_RANDOM_TURNS));
    }
}

/*!
 * @brief 経験値を失わせ、耐久力を下げる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 経験値は経験値保持があれば失わない。耐久力は do_dec_stat() で下げるので、維持されていれば下がらず、下がるのは現在値である。
 * 悪夢モードでは、維持されていても下がることがあり、最大値も下がることがある
 */
void DeathSpellBacklash::drain(PlayerType *player_ptr) const
{
    const auto exp_loss_odds = this->get_exp_loss_odds();
    if (exp_loss_odds && one_in_(*exp_loss_odds) && !player_ptr->hold_exp) {
        lose_exp(player_ptr, this->get_exp_loss());
    }

    if (this->can_lower_constitution() && one_in_(CONSTITUTION_LOSS_ODDS)) {
        (void)do_dec_stat(player_ptr, A_CON);
    }
}
