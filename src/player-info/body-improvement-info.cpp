/*!
 * @file body-improvement-info.cpp
 * @brief 自己分析に載せる、肉体と能力の強化の説明
 */

#include "player-info/body-improvement-info.h"
#include "player-info/self-info-util.h"
#include "player/player-status-flags.h"
#include "player/player-status.h"
#include "spell-realm/spells-crusade.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"
#include "util/bit-flags-calculator.h"

/*!< @todo 並び順の都合で連番を付ける。まとめても良いならまとめてしまう予定 */
void set_body_improvement_info_1(PlayerType *player_ptr, self_info_type *self_ptr)
{
    const auto effects = player_ptr->effects();
    if (is_blessed(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは高潔さを感じている。", "You feel rightous."));
    }

    if (is_hero(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたはヒーロー気分だ。", "You feel heroic."));
    }

    if (is_shero(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは戦闘狂だ。", "You are in a battle rage."));
    }

    if (effects->protection().is_active()) {
        self_ptr->info_list.emplace_back(_("あなたは邪悪なる存在から守られている。", "You are protected from evil."));
    }

    if (player_ptr->shield) {
        self_ptr->info_list.emplace_back(_("あなたは神秘のシールドで守られている。", "You are protected by a mystic shield."));
    }

    if (is_invuln(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは現在傷つかない。", "You are temporarily invulnerable."));
    }

    if (player_ptr->wraith_form) {
        self_ptr->info_list.emplace_back(_("あなたは一時的に幽体化している。", "You are temporarily incorporeal."));
    }
}

/*!< @todo 並び順の都合で連番を付ける。まとめても良いならまとめてしまう予定 */
void set_body_improvement_info_2(PlayerType *player_ptr, self_info_type *self_ptr)
{
    if (player_ptr->new_spells) {
        self_ptr->info_list.emplace_back(_("あなたは呪文や祈りを学ぶことができる。", "You can learn some spells/prayers."));
    }

    if (player_ptr->word_recall) {
        self_ptr->info_list.emplace_back(_("あなたはすぐに帰還するだろう。", "You will soon be recalled."));
    }

    if (player_ptr->alter_reality) {
        self_ptr->info_list.emplace_back(_("あなたはすぐにこの世界を離れるだろう。", "You will soon be altered."));
    }

    if (player_ptr->see_infra) {
        self_ptr->info_list.emplace_back(_("あなたの瞳は赤外線に敏感である。", "Your eyes are sensitive to infrared light."));
    }

    if (player_ptr->see_inv) {
        self_ptr->info_list.emplace_back(_("あなたは透明なモンスターを見ることができる。", "You can see invisible creatures."));
    }

    if (player_ptr->levitation) {
        self_ptr->info_list.emplace_back(_("あなたは飛ぶことができる。", "You can fly."));
    }

    if (player_ptr->free_act) {
        self_ptr->info_list.emplace_back(_("あなたは麻痺知らずの効果を持っている。", "You have free action."));
    }

    if (player_ptr->regenerate) {
        self_ptr->info_list.emplace_back(_("あなたは素早く体力を回復する。", "You regenerate quickly."));
    }

    if (player_ptr->slow_digest) {
        self_ptr->info_list.emplace_back(_("あなたは食欲が少ない。", "Your appetite is small."));
    }
}

/*!< @todo 並び順の都合で連番を付ける。まとめても良いならまとめてしまう予定 */
void set_body_improvement_info_3(PlayerType *player_ptr, self_info_type *self_ptr)
{
    if (player_ptr->hold_exp) {
        self_ptr->info_list.emplace_back(_("あなたは自己の経験値をしっかりと維持する。", "You have a firm hold on your experience."));
    }

    if (has_reflect(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは矢の呪文を反射する。", "You reflect bolt spells."));
    }

    if (has_resist_curse(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたはより強く呪いに抵抗できる。", "You can resist curses powerfully."));
    }

    if (has_sh_fire(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは炎のオーラに包まれている。", "You are surrounded with a fiery aura."));
    }

    if (get_player_flags(player_ptr, TR_SELF_FIRE)) {
        self_ptr->info_list.emplace_back(_("あなたは身を焼く炎に包まれている。", "You are being damaged with fire."));
    }

    if (has_sh_elec(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは電気のオーラに包まれている。", "You are surrounded with an electricity aura."));
    }

    if (get_player_flags(player_ptr, TR_SELF_ELEC)) {
        self_ptr->info_list.emplace_back(_("あなたは身を焦がす電撃に包まれている。", "You are being damaged with electricity."));
    }

    if (has_sh_cold(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは冷気のオーラに包まれている。", "You are surrounded with an aura of coldness."));
    }

    if (get_player_flags(player_ptr, TR_SELF_COLD)) {
        self_ptr->info_list.emplace_back(_("あなたは身も凍る冷気に包まれている。", "You are being damaged with coldness."));
    }

    if (player_ptr->tim_sh_holy) {
        self_ptr->info_list.emplace_back(_("あなたは聖なるオーラに包まれている。", "You are surrounded with a holy aura."));
    }

    if (player_ptr->tim_sh_touki) {
        self_ptr->info_list.emplace_back(_("あなたは闘気のオーラに包まれている。", "You are surrounded with an energy aura."));
    }

    if (player_ptr->anti_magic) {
        self_ptr->info_list.emplace_back(_("あなたは反魔法シールドに包まれている。", "You are surrounded by an anti-magic shell."));
    }

    if (player_ptr->anti_tele) {
        self_ptr->info_list.emplace_back(_("あなたはテレポートできない。", "You cannot teleport."));
    }

    if (player_ptr->lite) {
        self_ptr->info_list.emplace_back(_("あなたの身体は光っている。", "You are carrying a permanent light."));
    }

    if (player_ptr->warning) {
        self_ptr->info_list.emplace_back(_("あなたは行動の前に危険を察知することができる。", "You will be warned before dangerous actions."));
    }

    if (player_ptr->dec_mana) {
        self_ptr->info_list.emplace_back(_("あなたは少ない消費魔力で魔法を唱えることができる。", "You can cast spells with fewer mana points."));
    }

    if (player_ptr->easy_spell) {
        self_ptr->info_list.emplace_back(_("あなたは低い失敗率で魔法を唱えることができる。", "Your magic fails less often."));
    }

    if (player_ptr->mighty_throw) {
        self_ptr->info_list.emplace_back(_("あなたは強く物を投げる。", "You can throw objects powerfully."));
    }
}

/*!< @todo 並び順の都合で連番を付ける。まとめても良いならまとめてしまう予定 */
void set_body_improvement_info_4(PlayerType *player_ptr, self_info_type *self_ptr)
{
    if (has_resist_fear(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは全く恐怖を感じない。", "You are completely fearless."));
    }

    if (has_resist_blind(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたの目は盲目への耐性を持っている。", "Your eyes are resistant to blindness."));
    }

    if (has_resist_time(player_ptr)) {
        self_ptr->info_list.emplace_back(_("あなたは時間逆転への耐性を持っている。", "You are resistant to time."));
    }
}

/*!
 * @brief 破邪領域と暗黒領域の時限効果の説明を、自己分析に足す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param self_ptr 自己分析の情報
 * @details 並び順の都合で連番を付けている
 */
void set_body_improvement_info_5(PlayerType *player_ptr, self_info_type *self_ptr)
{
    if (player_ptr->tim_exorcism > 0) {
        if (has_kill_demon_from_exorcism(player_ptr)) {
            self_ptr->info_list.emplace_back(_("あなたはデーモンの天敵である。", "You are a great bane of demons."));
        } else if (has_slay_demon_from_exorcism(player_ptr)) {
            self_ptr->info_list.emplace_back(_("あなたはデーモンに対して神聖なる力を発揮する。", "You strikes at demons with holy wrath."));
        }
        self_ptr->info_list.emplace_back(_("あなたはデーモンのエネルギーを吸い取る。", "You drain energy from demons."));
        if (has_kill_undead_from_exorcism(player_ptr)) {
            self_ptr->info_list.emplace_back(_("あなたはアンデッドの天敵である。", "You are a great bane of undeads."));
        } else if (has_slay_undead_from_exorcism(player_ptr)) {
            self_ptr->info_list.emplace_back(_("あなたはアンデッドに対して神聖なる力を発揮する。", "You strikes at undead with holy wrath."));
        }
        self_ptr->info_list.emplace_back(_("あなたはアンデッドのエネルギーを吸い取る。", "You drain energy from undead."));
    }

    if ((player_ptr->tim_night_sight > 0) || any_bits(player_ptr->see_nocto, FLAG_CAUSE_RACE)) {
        self_ptr->info_list.emplace_back(_("あなたは暗闇を見通すことができる。", "You can see in the dark."));
    }

    if (player_ptr->tim_res_horror > 0) {
        self_ptr->info_list.emplace_back(_("あなたは狂気を誘う姿に抵抗することがある。", "You sometimes resist sanity-blasting sights."));
    }

    if (player_ptr->tim_sh_dark > 0) {
        self_ptr->info_list.emplace_back(_("あなたは暗黒のオーラに包まれている。", "You are surrounded with a dark aura."));
    }

    if (player_ptr->tim_reaper_hand > 0) {
        self_ptr->info_list.emplace_back(_("あなたは生命のあるモンスターに対して強い力を発揮する。", "You strike at living monsters with extra force."));
        self_ptr->info_list.emplace_back(_("あなたは生命のあるモンスターの生命力を吸い取る。", "You drain life from living monsters."));
    }
}
