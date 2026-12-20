/*!
 * @file melee-spell.cpp
 * @brief モンスターからモンスターへの魔法
 */

#include "melee/melee-spell.h"
#include "core/disturbance.h"
#include "melee/melee-spell-flags-checker.h"
#include "melee/melee-spell-util.h"
#include "monster/monster-describer.h"
#include "monster/monster-info.h"
#include "monster/monster-status.h"
#include "mspell/assign-monster-spell.h"
#include "mspell/mspell-checker.h"
#include "mspell/mspell-result.h"
#include "mspell/mspell-util.h"
#include "player-base/player-class.h"
#include "player-info/mane-data-type.h"
#include "spell-realm/spells-hex.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "timed-effect/timed-effects.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "world/world.h"
#ifdef JP
#else
#endif

static bool try_melee_spell(PlayerType *player_ptr, melee_spell_type *ms_ptr)
{
    if (spell_is_inate(ms_ptr->thrown_spell) || (!ms_ptr->in_no_magic_dungeon && (!ms_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::STUN) || one_in_(2)))) {
        return false;
    }

    disturb(player_ptr, true, true);
    if (ms_ptr->see_m) {
        msg_print(_("{}は呪文を唱えようとしたが失敗した。", "{} tries to cast a spell, but fails."), str_upcase_first(ms_ptr->m_name));
    }

    return true;
}

static bool disturb_melee_spell(PlayerType *player_ptr, melee_spell_type *ms_ptr)
{
    if (spell_is_inate(ms_ptr->thrown_spell) || !SpellHex(player_ptr).check_hex_barrier(ms_ptr->m_idx, HEX_ANTI_MAGIC)) {
        return false;
    }

    if (ms_ptr->see_m) {
        msg_print(_("反魔法バリアが{}の呪文をかき消した。", "Anti-magic barrier cancels the spell which {} casts."), ms_ptr->m_name);
    }

    return true;
}

static void process_special_melee_spell(PlayerType *player_ptr, melee_spell_type *ms_ptr)
{
    PlayerClass pc(player_ptr);
    bool is_special_magic = ms_ptr->m_ptr->ml;
    is_special_magic &= ms_ptr->maneable;
    is_special_magic &= AngbandWorld::get_instance().timewalk_m_idx == 0;
    is_special_magic &= !player_ptr->effects()->blindness().is_active();
    is_special_magic &= pc.equals(PlayerClassType::IMITATOR);
    is_special_magic &= ms_ptr->thrown_spell != MonsterAbilityType::SPECIAL;
    if (!is_special_magic) {
        return;
    }

    auto mane_data = pc.get_specific_data<mane_data_type>();

    if (mane_data->mane_list.size() == MAX_MANE) {
        mane_data->mane_list.pop_front();
    }

    mane_data->mane_list.push_back({ ms_ptr->thrown_spell, ms_ptr->dam });
    mane_data->new_mane = true;
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::IMITATION);
}

/*!
 * @brief 視認できていれば、使った能力と見た魔法の種類数を種族の記録へ残す
 * @param ms_ptr モンスター同士の魔法攻撃
 * @param record 術者の種族記録。呪文の実行前に取得する
 */
static void process_rememberance(melee_spell_type *ms_ptr, MonraceRecord &record)
{
    if (!ms_ptr->can_remember) {
        return;
    }

    record.learn_ability(ms_ptr->thrown_spell);
    record.increment_seen_spell_kinds_count();
}

/*!
 * @brief モンスターが敵モンスターに特殊能力を使う処理のメインルーチン /
 * Monster tries to 'cast a spell' (or breath, etc) at another monster.
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param m_idx 術者のモンスターID
 * @return 実際に特殊能力を使った場合TRUEを返す
 * @details
 * The player is only disturbed if able to be affected by the spell.
 */
bool monst_spell_monst(PlayerType *player_ptr, MONSTER_IDX m_idx)
{
    melee_spell_type tmp_ms(player_ptr, m_idx);
    melee_spell_type *ms_ptr = &tmp_ms;
    if (!check_melee_spell_set(player_ptr, ms_ptr)) {
        return false;
    }

    ms_ptr->m_name = monster_desc(player_ptr, *ms_ptr->m_ptr, 0x00);
    ms_ptr->thrown_spell = rand_choice(ms_ptr->spells);
    if (ms_ptr->m_ptr->is_riding()) {
        disturb(player_ptr, true, true);
    }

    if (try_melee_spell(player_ptr, ms_ptr) || disturb_melee_spell(player_ptr, ms_ptr)) {
        return true;
    }

    ms_ptr->can_remember = is_original_ap_and_seen(player_ptr, *ms_ptr->m_ptr);
    auto &record = ms_ptr->m_ptr->get_record();
    const auto res = monspell_to_monster(player_ptr, ms_ptr->thrown_spell, ms_ptr->y, ms_ptr->x, m_idx, ms_ptr->target_idx, false);
    if (!res.valid) {
        return false;
    }

    ms_ptr->dam = res.dam;
    process_special_melee_spell(player_ptr, ms_ptr);
    process_rememberance(ms_ptr, record);
    if (player_ptr->is_dead && !player_ptr->current_floor_ptr->inside_arena) {
        record.increment_killed_player_count();
    }

    return true;
}
