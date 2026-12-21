/*!
 * @file snatcher.cpp
 * @date 2026/12/20
 * @brief 憑依術師の、憑依先の身体に関する判定と取得を扱うクラスの実装
 */

#include "mind/snatcher.h"
#include "inventory/inventory-slot-types.h"
#include "monster-race/race-kind-flags.h"
#include "player-base/player-class.h"
#include "player-info/class-info.h"
#include "player-info/snatcher-data.h"
#include "player/player-personality.h"
#include "player/player-status-flags.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/player-type-definition.h"

namespace {
constexpr SnatcherSymbolBonus ZERO_SKILL_BONUS{};
}

Snatcher::Snatcher(PlayerType *player_ptr)
    : player_ptr(player_ptr)
{
}

/*!
 * @brief プレイヤーが憑依術師かを返す
 */
bool Snatcher::is_snatcher() const
{
    return PlayerClass(this->player_ptr).equals(PlayerClassType::SNATCHER);
}

/*!
 * @brief 憑依術師の職業固有データを返す
 * @return 憑依術師でなければ nullptr
 */
std::shared_ptr<SnatcherData> Snatcher::get_data() const
{
    return PlayerClass(this->player_ptr).get_specific_data<SnatcherData>();
}

/*!
 * @brief 現在の身体を返す
 * @details 職業固有データが無い場合は、初期の身体 (見習戦士) を返す
 */
SnatcherBody Snatcher::get_body() const
{
    const auto data = this->get_data();
    if (data) {
        return SnatcherBody(data->get_monrace());
    }

    return SnatcherBody(MonraceList::get_instance().get_monrace(SnatcherData::get_first_monrace_id()));
}

/*!
 * @brief 憑依先の身体から得られるアイテムの特性フラグを返す
 * @details 憑依術師でなければ、空のフラグを返す
 */
TrFlags Snatcher::get_tr_flags() const
{
    return this->is_snatcher() ? this->get_body().get_tr_flags() : TrFlags();
}

/*!
 * @brief 憑依先の身体が、指定した耐性を持つかを返す
 * @details 憑依術師でなければ false
 */
bool Snatcher::has_resistance_flag(MonsterResistanceType flag) const
{
    return this->is_snatcher() && this->get_body().has_resistance_flag(flag);
}

/*!
 * @brief 憑依先の身体で、壁を通り抜けられるかを返す
 * @details 憑依術師でなければ false
 */
bool Snatcher::has_pass_wall() const
{
    return this->is_snatcher() && this->get_body().has_pass_wall();
}

/*!
 * @brief 憑依先の身体で、壁を掘り進めるかを返す
 * @details 憑依術師でなければ false
 */
bool Snatcher::has_kill_wall() const
{
    return this->is_snatcher() && this->get_body().has_kill_wall();
}

/*!
 * @brief 憑依先の身体から得られる、能力値の補正値を返す
 * @details 憑依術師でなければ 0
 */
int16_t Snatcher::get_stat_bonus(int ability) const
{
    return this->is_snatcher() ? this->get_body().get_stat_bonus(ability) : 0;
}

/*!
 * @brief 憑依先の身体から得られる、加速の補正値を返す
 * @details 憑依術師でなければ 0
 */
int16_t Snatcher::get_speed_bonus() const
{
    return this->is_snatcher() ? this->get_body().get_speed_bonus() : 0;
}

/*!
 * @brief 憑依先の身体から得られる、ACの補正値を返す
 * @details 憑依術師でなければ 0
 */
int16_t Snatcher::get_ac_bonus() const
{
    return this->is_snatcher() ? this->get_body().get_ac_bonus() : 0;
}

/*!
 * @brief 憑依先の身体から得られる、赤外線視力の補正値を返す
 * @details 憑依術師でなければ 0
 */
int16_t Snatcher::get_infravision_bonus() const
{
    return this->is_snatcher() ? this->get_body().get_infravision_bonus() : 0;
}

/*!
 * @brief 身体から得られるスキル補正を返す
 * @return 憑依術師でなければ、全て0の補正
 */
const SnatcherSymbolBonus &Snatcher::get_skill_bonus() const
{
    return this->is_snatcher() ? this->get_body().get_skill_bonus() : ZERO_SKILL_BONUS;
}

/*!
 * @brief 指定した装備スロットが、現在の身体で装備できない部位かを返す
 */
bool Snatcher::is_unwieldable_slot(int slot) const
{
    return this->is_snatcher() && !this->get_body().can_wield(slot);
}

/*!
 * @brief 憑依先モンスターの打撃で攻撃する (武器を使わず身体で戦う) かを返す
 * @details 打撃を得られる身体 (獣型) で、両手に武器を持っていない場合のみ。副手に武器があれば、その武器で攻撃する。
 */
bool Snatcher::uses_body_attack() const
{
    return this->is_snatcher() && this->get_body().has_combat_traits() && !this->player_ptr->inventory[INVEN_MAIN_HAND]->is_valid() && !can_attack_with_sub_hand(this->player_ptr);
}

/*!
 * @brief 素手での近接命中への加算値 (レベル) を返す
 */
int16_t Snatcher::get_melee_skill_bonus() const
{
    return this->uses_body_attack() ? static_cast<int16_t>(this->player_ptr->lev) : 0;
}

/*!
 * @brief 現在の身体で到達できる最大レベルを返す
 */
int Snatcher::get_max_level() const
{
    return this->get_body().get_max_level();
}

/*!
 * @brief 現在の身体のレベル上限に達しているかを返す
 */
bool Snatcher::is_level_capped() const
{
    return this->is_snatcher() && (this->player_ptr->lev >= this->get_max_level());
}

/*!
 * @brief 現在の身体を使ったときの、プレイヤーのヒットダイスを返す (身体 + 職業 + 性格。種族は含めない)
 * @details 最大HPには、この値を「元のヒットダイス (種族 + 職業 + 性格)」で割った比を掛ける
 */
int Snatcher::get_hit_dice() const
{
    return this->get_body().get_hit_dice() + cp_ptr->c_mhp + ap_ptr->a_mhp;
}

/*!
 * @brief 称号欄に表示する身体の名前を返す
 */
std::string Snatcher::get_title() const
{
    return this->get_body().get_monrace().name.string();
}

/*!
 * @brief 現在の身体が骸骨か (食事が骸骨と同じになるか) を返す
 */
bool Snatcher::is_skeleton() const
{
    return this->is_snatcher() && this->get_body().get_monrace().symbol_char_is_any_of("s");
}

/*!
 * @brief 現在の身体が不死の存在か (食物がほとんど栄養にならないか) を返す
 */
bool Snatcher::is_undead() const
{
    return this->is_snatcher() && this->get_body().get_monrace().kind_flags.has(MonsterKindType::UNDEAD);
}
