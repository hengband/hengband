/*!
 * @file player-melee-attack.cpp
 * @date 2026/12/20
 * @brief プレイヤーが近接攻撃をしようとするときの、攻撃の可否の判定と、攻撃方法の振り分けの実装
 */

#include "player-attack/player-melee-attack.h"
#include "artifact/fixed-art-types.h"
#include "avatar/avatar.h"
#include "core/asking-player.h"
#include "core/disturbance.h"
#include "core/stuff-handler.h"
#include "dungeon/dungeon-flag-types.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "mind/snatcher.h"
#include "monster-race/race-kind-flags.h"
#include "monster/monster-describer.h"
#include "monster/monster-timed-effects.h"
#include "player-attack/mutation-attack.h"
#include "player-attack/player-attack.h"
#include "player-attack/snatcher-body-attack.h"
#include "player-base/player-class.h"
#include "player-info/equipment-info.h"
#include "player-info/samurai-data-type.h"
#include "player-status/player-energy.h"
#include "player-status/player-hand-types.h"
#include "player/attack-defense-types.h"
#include "player/player-skill.h"
#include "player/player-status-flags.h"
#include "player/player-status.h"
#include "status/action-setter.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"
#include "tracking/lore-tracker.h"
#include "util/string-processor.h"
#include "view/display-messages.h"

PlayerMeleeAttack::PlayerMeleeAttack(PlayerType *player_ptr, const Pos2D &pos, combat_options mode)
    : player_ptr(player_ptr)
    , pos(pos)
    , mode(mode)
    , m_idx(player_ptr->current_floor_ptr->get_grid(pos).m_idx)
    , monster(player_ptr->current_floor_ptr->m_list[m_idx])
    , monrace(monster.get_monrace())
{
}

/*!
 * @brief 近接攻撃を行う
 * @return 攻撃を受けたモンスターが死亡したら true。攻撃しなかった場合は false
 * @details 攻撃できなければ何もせずに終わる。
 * 攻撃できる場合は、攻撃の前に徳と熟練度を処理し、武器・憑依先の打撃・変異の順に攻撃してから、恐怖の表示などの後始末をする。
 */
bool PlayerMeleeAttack::execute()
{
    disturb(this->player_ptr, false, true);
    PlayerEnergy(this->player_ptr).set_player_turn_energy(100);
    if (!this->can_attack()) {
        this->show_cannot_attack_message();
        return false;
    }

    this->m_name = monster_desc(this->player_ptr, this->monster, 0);
    this->track_target();
    if (this->is_blocked()) {
        return false;
    }

    this->lose_virtues_by_hitting_sleeper();
    this->gain_skill_exp();
    this->player_ptr->riding_t_m_idx = this->m_idx;
    this->strike();
    if (!this->result.mdeath && !this->player_ptr->is_dead && this->is_target_in_reach()) {
        this->result = MutationAttack(this->player_ptr, this->m_idx, this->result.fear).execute();
    }

    this->show_fear_message();
    this->cancel_iai_stance();
    return this->result.mdeath;
}

/*!
 * @brief 対象が生きていて、今のプレイヤーの位置から隣接しているか
 * @details 盗む打撃による転移や地震で、位置関係が変わった場合は、変異による追撃ができない
 */
bool PlayerMeleeAttack::is_target_in_reach() const
{
    if (!this->monster.is_valid()) {
        return false;
    }

    return Grid::calc_distance(this->player_ptr->get_position(), this->monster.get_position()) <= 1;
}

/*!
 * @brief 武器・素手・変異のいずれかで攻撃できるか
 */
bool PlayerMeleeAttack::can_attack() const
{
    return can_attack_with_main_hand(this->player_ptr) || can_attack_with_sub_hand(this->player_ptr) || MutationAttack::is_available(this->player_ptr);
}

/*!
 * @brief 攻撃できないことを表示する
 * @details 両手がふさがっているときは、その旨も表示する
 */
void PlayerMeleeAttack::show_cannot_attack_message() const
{
    sound(SoundKind::ATTACK_FAILED);
    msg_print(_("{}攻撃できない。", "You cannot attack."), (empty_hands(this->player_ptr, false) == EMPTY_HAND_NONE) ? "両手がふさがって" : "");
}

/*!
 * @brief 見えている攻撃対象を、モンスターの思い出と体力のバーに表示する
 * @details 幻覚中は、思い出を表示しない
 */
void PlayerMeleeAttack::track_target() const
{
    if (!this->monster.ml) {
        return;
    }

    if (!this->player_ptr->effects()->hallucination().is_active()) {
        LoreTracker::get_instance().set_trackee(this->monster.ap_r_idx);
    }

    health_track(this->player_ptr, this->m_idx);
}

/*!
 * @brief 朦朧・混乱・幻覚のいずれでもなく、攻撃対象が見えているか
 */
bool PlayerMeleeAttack::is_clear_headed() const
{
    const auto effects = this->player_ptr->effects();
    const auto is_impaired = effects->stun().is_active() || effects->confusion().is_active() || effects->hallucination().is_active();
    return !is_impaired && this->monster.ml;
}

/*!
 * @brief 攻撃をやめる理由があるか
 * @details 理由があれば、その理由のメッセージを表示する。理由は、次の順に調べる。
 * 斬鉄剣で女性を斬れない、攻撃できないダンジョン、プレイヤーが確認を断った、恐怖で攻撃できない。
 */
bool PlayerMeleeAttack::is_blocked() const
{
    return this->is_blocked_by_zantetsu() || this->is_blocked_by_dungeon() || this->is_declined() || this->is_blocked_by_fear();
}

/*!
 * @brief 斬鉄剣で、女性のモンスターを攻撃できないか
 * @details 朦朧・混乱・幻覚のどれでもなく、相手が見えているときに限る
 */
bool PlayerMeleeAttack::is_blocked_by_zantetsu() const
{
    if (!this->monrace.is_female() || !this->is_clear_headed() || !this->player_ptr->is_wielding(FixedArtifactId::ZANTETSU)) {
        return false;
    }

    sound(SoundKind::ATTACK_FAILED);
    msg_print(_("拙者、おなごは斬れぬ！", "I can not attack women!"));
    return true;
}

/*!
 * @brief 攻撃できないダンジョンか
 */
bool PlayerMeleeAttack::is_blocked_by_dungeon() const
{
    if (this->player_ptr->current_floor_ptr->get_dungeon_definition().flags.has_not(DungeonFeatureType::NO_MELEE)) {
        return false;
    }

    sound(SoundKind::ATTACK_FAILED);
    msg_print(_("なぜか攻撃することができない。", "Something prevents you from attacking."));
    return true;
}

/*!
 * @brief 敵対していない相手を攻撃することを、プレイヤーが断ったか
 * @details 狂戦士と、ブラックブレード (ストームブリンガー) の使い手は、確認せずに攻撃する。
 * 攻撃すると決めたら、徳が下がる
 */
bool PlayerMeleeAttack::is_declined() const
{
    if (this->monster.is_hostile() || !this->is_clear_headed() || is_shero(this->player_ptr)) {
        return false;
    }

    if (this->player_ptr->is_wielding(FixedArtifactId::STORMBRINGER)) {
        msg_print(_("黒い刃は強欲に{}を攻撃した！", "Your black blade greedily attacks {}!"), this->m_name);
        this->lose_virtues_by_hitting_peaceful();
        return false;
    }

    if (PlayerClass(this->player_ptr).equals(PlayerClassType::BERSERKER)) {
        return false;
    }

    if (!input_check(_("本当に攻撃しますか？", "Really hit it? "))) {
        msg_print(_("{}を攻撃するのを止めた。", "You stop to avoid hitting {}."), this->m_name);
        return true;
    }

    this->lose_virtues_by_hitting_peaceful();
    return false;
}

/*!
 * @brief 恐怖状態で攻撃できないか
 * @details 攻撃できないときは、相手が目を覚ます
 */
bool PlayerMeleeAttack::is_blocked_by_fear() const
{
    if (!this->player_ptr->effects()->fear().is_active()) {
        return false;
    }

    sound(SoundKind::ATTACK_FAILED);
    if (this->monster.ml) {
        msg_print(_("恐くて{}を攻撃できない！", "You are too fearful to attack {}!"), this->m_name);
    } else {
        msg_print(_("そっちには何か恐いものがいる！", "There is something scary in your way!"));
    }

    (void)this->player_ptr->current_floor_ptr->set_monster_timed_effect(this->m_idx, MonsterTimedEffect::SLEEP, 0);
    return true;
}

/*!
 * @brief 敵対していない相手を攻撃したことで、徳を変える
 */
void PlayerMeleeAttack::lose_virtues_by_hitting_peaceful() const
{
    chg_virtue(this->player_ptr, Virtue::INDIVIDUALISM, 1);
    chg_virtue(this->player_ptr, Virtue::HONOUR, -1);
    chg_virtue(this->player_ptr, Virtue::JUSTICE, -1);
    chg_virtue(this->player_ptr, Virtue::COMPASSION, -1);
}

/*!
 * @brief 眠っている相手を攻撃すると、善良な相手でなくても、たまに徳が下がる
 */
void PlayerMeleeAttack::lose_virtues_by_hitting_sleeper() const
{
    if (!this->monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
        return;
    }

    if (this->monrace.kind_flags.has_not(MonsterKindType::EVIL) || one_in_(5)) {
        chg_virtue(this->player_ptr, Virtue::COMPASSION, -1);
    }

    if (this->monrace.kind_flags.has_not(MonsterKindType::EVIL) || one_in_(5)) {
        chg_virtue(this->player_ptr, Virtue::HONOUR, -1);
    }
}

/*!
 * @brief 二刀流と乗馬の熟練度を上げる
 */
void PlayerMeleeAttack::gain_skill_exp() const
{
    const auto is_two_weapon = can_attack_with_main_hand(this->player_ptr) && can_attack_with_sub_hand(this->player_ptr);
    if (is_two_weapon && (((this->player_ptr->skill_exp[PlayerSkillKindType::TWO_WEAPON] - 1000) / 200) < this->monrace.level)) {
        PlayerSkill(this->player_ptr).gain_two_weapon_skill_exp();
    }

    if (this->player_ptr->riding) {
        PlayerSkill(this->player_ptr).gain_riding_skill_exp_on_melee_attack(this->monrace);
    }
}

/*!
 * @brief 憑依術師が武器を持たずに攻撃するなら憑依先の打撃で、それ以外なら武器や素手で攻撃する
 */
void PlayerMeleeAttack::strike()
{
    if (Snatcher(this->player_ptr).uses_body_attack()) {
        this->result = SnatcherBodyAttack(this->player_ptr, this->pos).execute();
        return;
    }

    this->strike_with_weapons();
}

/*!
 * @brief 主手、副手の順に攻撃する。主手の攻撃で相手が死んだら、副手では攻撃しない
 */
void PlayerMeleeAttack::strike_with_weapons()
{
    if (can_attack_with_main_hand(this->player_ptr)) {
        exe_player_attack_to_monster(this->player_ptr, this->pos.y, this->pos.x, &this->result.fear, &this->result.mdeath, 0, this->mode);
    }

    if (can_attack_with_sub_hand(this->player_ptr) && !this->result.mdeath) {
        exe_player_attack_to_monster(this->player_ptr, this->pos.y, this->pos.x, &this->result.fear, &this->result.mdeath, 1, this->mode);
    }
}

/*!
 * @brief 攻撃を受けて見えているモンスターが恐怖したら、その表示をする
 * @details 倒した場合は表示しない
 */
void PlayerMeleeAttack::show_fear_message() const
{
    if (!this->result.fear || !this->monster.ml || this->result.mdeath) {
        return;
    }

    sound(SoundKind::FLEE);
    msg_print(_("{}は恐怖して逃げ出した！", "{} flees in terror!"), str_upcase_first(this->m_name));
}

/*!
 * @brief 居合の構えは、居合で攻撃していないか、相手を倒したら解く
 */
void PlayerMeleeAttack::cancel_iai_stance() const
{
    if (PlayerClass(this->player_ptr).samurai_stance_is(SamuraiStanceType::IAI) && ((this->mode != HISSATSU_IAI) || this->result.mdeath)) {
        set_action(this->player_ptr, ACTION_NONE);
    }
}
