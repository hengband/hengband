/*!
 * @brief モンスター同士の打撃後処理 / Melee post-process.
 * @date 2014/01/17
 * @author
 * Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke\n
 * This software may be copied and distributed for educational, research,\n
 * and not for profit purposes provided that this copyright and statement\n
 * are included in all such copies.  Other copyrights may also apply.\n
 * 2014 Deskull rearranged comment for Doxygen.\n
 * @details
 */

#include "melee/melee-postprocess.h"
#include "core/disturbance.h"
#include "floor/geometry.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "monster-floor/monster-death.h"
#include "monster-floor/monster-remover.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "monster/monster-status.h"
#include "monster/monster-timed-effects.h"
#include "pet/pet-fall-off.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "tracking/health-bar-tracker.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include <string>

// Melee-post-process-type
struct mam_pp_type {
    mam_pp_type(PlayerType *player_ptr, MONSTER_IDX m_idx, int dam, bool *dead, bool *fear, std::string_view note, MONSTER_IDX src_idx);
    MONSTER_IDX m_idx;
    MonsterEntity *m_ptr;
    int dam;
    bool *dead;
    bool *fear;
    std::string note;
    MONSTER_IDX src_idx;
    bool seen;
    bool known; /* Can the player be aware of this attack? */
    std::string m_name;
};

mam_pp_type::mam_pp_type(PlayerType *player_ptr, MONSTER_IDX m_idx, int dam, bool *dead, bool *fear, std::string_view note, MONSTER_IDX src_idx)
    : m_idx(m_idx)
    , m_ptr(&player_ptr->current_floor_ptr->m_list[m_idx])
    , dam(dam)
    , dead(dead)
    , fear(fear)
    , note(note)
    , src_idx(src_idx)
{
    this->seen = is_seen(player_ptr, *this->m_ptr);
    this->known = this->m_ptr->cdis <= MAX_PLAYER_SIGHT;
    this->m_name = monster_desc(player_ptr, *this->m_ptr, 0);
}

static void prepare_redraw(mam_pp_type *mam_pp_ptr)
{
    if (!mam_pp_ptr->m_ptr->ml) {
        return;
    }

    HealthBarTracker::get_instance().set_flags_if_shown(mam_pp_ptr->m_idx, *mam_pp_ptr->m_ptr);
}

/*!
 * @brief モンスターが無敵だった場合の処理
 * @param mam_pp_ptr 標的モンスター構造体への参照ポインタ
 * @return 無敵ノーダメならTRUE、無敵でないか無敵を貫通したらFALSE
 */
static bool process_invulnerability(mam_pp_type *mam_pp_ptr)
{
    if (!mam_pp_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::INVULNERABILITY) || one_in_(PENETRATE_INVULNERABILITY)) {
        return false;
    }

    if (mam_pp_ptr->seen) {
        msg_print(_("{}はダメージを受けない。", "{} is unharmed."), str_upcase_first(mam_pp_ptr->m_name));
    }

    return true;
}

/*!
 * @brief 魔法完全防御持ちの処理
 * @param mam_pp_ptr 標的モンスター構造体への参照ポインタ
 * @return ノーダメならTRUE、 そうでないならFALSE
 */
static bool process_all_resistances(mam_pp_type *mam_pp_ptr)
{
    const auto &monrace = mam_pp_ptr->m_ptr->get_monrace();
    if (monrace.resistance_flags.has_not(MonsterResistanceType::RESIST_ALL)) {
        return false;
    }

    if (mam_pp_ptr->dam > 0) {
        mam_pp_ptr->dam /= 100;
        if ((mam_pp_ptr->dam == 0) && one_in_(3)) {
            mam_pp_ptr->dam = 1;
        }
    }

    if (mam_pp_ptr->dam != 0) {
        return false;
    }

    if (mam_pp_ptr->seen) {
        msg_print(_("{}はダメージを受けない。", "{} is unharmed."), str_upcase_first(mam_pp_ptr->m_name));
    }

    return true;
}

/*!
 * @brief モンスター死亡時のメッセージ表示
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param mam_pp_ptr 標的モンスター構造体への参照ポインタ
 * @details
 * 見えない位置で死んだら何も表示しない
 * 爆発して粉々になった等ならその旨を、残りは生命か無生命かで分岐
 */
static void print_monster_dead_by_monster(PlayerType *player_ptr, mam_pp_type *mam_pp_ptr)
{
    if (!mam_pp_ptr->known) {
        return;
    }

    mam_pp_ptr->m_name = monster_desc(player_ptr, *mam_pp_ptr->m_ptr, MD_TRUE_NAME);
    if (!mam_pp_ptr->seen) {
        player_ptr->current_floor_ptr->monster_noise = true;
        return;
    }

    if (!mam_pp_ptr->note.empty()) {
        const auto kill_sound = mam_pp_ptr->m_ptr->has_living_flag() ? SoundKind::KILL : SoundKind::N_KILL;
        sound(kill_sound);
        msg_print("{}{}", str_upcase_first(mam_pp_ptr->m_name), mam_pp_ptr->note);
        return;
    }

    if (!mam_pp_ptr->m_ptr->has_living_flag()) {
        sound(SoundKind::N_KILL);
        msg_print(_("{}は破壊された。", "{} is destroyed."), str_upcase_first(mam_pp_ptr->m_name));
        return;
    }

    sound(SoundKind::KILL);
    msg_print(_("{}は殺された。", "{} is killed."), str_upcase_first(mam_pp_ptr->m_name));
}

/*!
 * @brief ダメージを受けたモンスターのHPが0未満になった際の処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param mam_pp_ptr 標的モンスター構造体への参照ポインタ
 * @return 死んだらTRUE、生きていたら (ユニークは＠以外の攻撃では死なない) FALSE
 */
static bool check_monster_hp(PlayerType *player_ptr, mam_pp_type *mam_pp_ptr)
{
    const auto &monrace = mam_pp_ptr->m_ptr->get_monrace();
    if (mam_pp_ptr->m_ptr->hp >= 0) {
        return false;
    }

    auto is_like_unique = monrace.kind_flags.has(MonsterKindType::UNIQUE);
    is_like_unique |= monrace.misc_flags.has(MonsterMiscType::QUESTOR);
    is_like_unique |= monrace.population_flags.has(MonsterPopulationType::NAZGUL);
    if (is_like_unique && !AngbandSystem::get_instance().is_phase_out()) {
        mam_pp_ptr->m_ptr->hp = 1;
        return false;
    }

    *(mam_pp_ptr->dead) = true;
    print_monster_dead_by_monster(player_ptr, mam_pp_ptr);
    monster_gain_exp(player_ptr, mam_pp_ptr->src_idx, mam_pp_ptr->m_ptr->r_idx);
    monster_death(player_ptr, mam_pp_ptr->m_idx, false, AttributeType::NONE);
    delete_monster_idx(player_ptr, mam_pp_ptr->m_idx);
    *(mam_pp_ptr->fear) = false;
    return true;
}

/*!
 * @brief 死亡等で恐慌状態をキャンセルする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param mam_pp_ptr 標的モンスター構造体への参照ポインタ
 */
static void cancel_fear_by_pain(PlayerType *player_ptr, mam_pp_type *mam_pp_ptr)
{
    const auto &m_ref = *mam_pp_ptr->m_ptr;
    const auto dam = mam_pp_ptr->dam;
    if (!m_ref.has_timed_effect(MonsterTimedEffect::FEAR) || (dam <= 0) || !player_ptr->current_floor_ptr->set_monster_timed_effect(mam_pp_ptr->m_idx, MonsterTimedEffect::FEAR, m_ref.get_timed_effect(MonsterTimedEffect::FEAR) - randint1(dam / 4))) {
        return;
    }

    *(mam_pp_ptr->fear) = false;
}

/*!
 * @biref HP残量などに応じてモンスターを恐慌状態にする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param mam_pp_ptr 標的モンスター構造体への参照ポインタ
 */
static void make_monster_fear(PlayerType *player_ptr, mam_pp_type *mam_pp_ptr)
{
    const auto &monrace = mam_pp_ptr->m_ptr->get_monrace();
    if (mam_pp_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::FEAR) || monrace.resistance_flags.has(MonsterResistanceType::NO_FEAR)) {
        return;
    }

    const auto percentage = (100L * mam_pp_ptr->m_ptr->hp) / mam_pp_ptr->m_ptr->maxhp;
    const auto can_make_fear = ((percentage <= 10) && (randint0(10) < percentage)) || ((mam_pp_ptr->dam >= mam_pp_ptr->m_ptr->hp) && evaluate_percent(80));
    if (!can_make_fear) {
        return;
    }

    *(mam_pp_ptr->fear) = true;
    (void)player_ptr->current_floor_ptr->set_monster_timed_effect(mam_pp_ptr->m_idx, MonsterTimedEffect::FEAR, (randint1(10) + (((mam_pp_ptr->dam >= mam_pp_ptr->m_ptr->hp) && (percentage > 7)) ? 20 : ((11 - percentage) * 5))));
}

/*!
 * @brief モンスター同士の乱闘による落馬処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param mam_pp_ptr 標的モンスター構造体への参照ポインタ
 */
static void fall_off_horse_by_melee(PlayerType *player_ptr, mam_pp_type *mam_pp_ptr)
{
    if (!mam_pp_ptr->m_ptr->is_riding() || (mam_pp_ptr->dam <= 0)) {
        return;
    }

    mam_pp_ptr->m_name = monster_desc(player_ptr, *mam_pp_ptr->m_ptr, 0);
    if (mam_pp_ptr->m_ptr->hp > mam_pp_ptr->m_ptr->maxhp / 3) {
        mam_pp_ptr->dam = (mam_pp_ptr->dam + 1) / 2;
    }

    if (process_fall_off_horse(player_ptr, (mam_pp_ptr->dam > 200) ? 200 : mam_pp_ptr->dam, false)) {
        msg_print(_("{}に振り落とされた！", "You have been thrown off from {}!"), mam_pp_ptr->m_name);
    }
}

/*!
 * @brief モンスターが敵モンスターに行う打撃処理 /
 * Hack, based on mon_take_hit... perhaps all monster attacks on other monsters should use this?
 * @param m_idx 目標となるモンスターの参照ID
 * @param dam ダメージ量
 * @param dead 目標となったモンスターの死亡状態を返す参照ポインタ
 * @param fear 目標となったモンスターの恐慌状態を返す参照ポインタ
 * @param note 目標モンスターが死亡した場合の特別メッセージ(nullptrならば標準表示を行う)
 * @param src_idx 打撃を行ったモンスターの参照ID
 * @todo 打撃が当たった時の後処理 (爆発持ちのモンスターを爆発させる等)なので、関数名を変更する必要あり
 */
void mon_take_hit_mon(PlayerType *player_ptr, MONSTER_IDX m_idx, int dam, bool *dead, bool *fear, std::string_view note, MONSTER_IDX src_idx)
{
    auto &floor = *player_ptr->current_floor_ptr;
    auto &monster = floor.m_list[m_idx];
    mam_pp_type tmp_mam_pp(player_ptr, m_idx, dam, dead, fear, note, src_idx);
    mam_pp_type *mam_pp_ptr = &tmp_mam_pp;
    *dead = false;
    prepare_redraw(mam_pp_ptr);
    (void)player_ptr->current_floor_ptr->set_monster_timed_effect(m_idx, MonsterTimedEffect::SLEEP, 0);

    if (monster.is_riding()) {
        disturb(player_ptr, true, true);
    }

    if (process_invulnerability(mam_pp_ptr) || process_all_resistances(mam_pp_ptr)) {
        return;
    }

    monster.hp -= mam_pp_ptr->dam;
    if (check_monster_hp(player_ptr, mam_pp_ptr)) {
        return;
    }

    cancel_fear_by_pain(player_ptr, mam_pp_ptr);
    make_monster_fear(player_ptr, mam_pp_ptr);
    if ((mam_pp_ptr->dam > 0) && !monster.is_pet() && !monster.is_friendly() && (mam_pp_ptr->src_idx != m_idx)) {
        const auto &monster_src = floor.m_list[src_idx];
        if (monster_src.is_pet() && !player_ptr->is_located_at({ monster.target_y, monster.target_x })) {
            monster.set_target(monster_src.get_position());
        }
    }

    fall_off_horse_by_melee(player_ptr, mam_pp_ptr);
}
