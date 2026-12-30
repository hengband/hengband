/*!
 * @file attack-chaos-effect.cpp
 * @brief 特殊属性武器で攻撃した際の追加効果処理
 * @details カオス属性、魔術属性、ゴールデンハンマー
 */

#include "player-attack/attack-chaos-effect.h"
#include "artifact/fixed-art-types.h"
#include "flavor/flavor-describer.h"
#include "flavor/object-flavor-types.h"
#include "inventory/inventory-object.h"
#include "inventory/inventory-slot-types.h"
#include "monster-race/race-ability-mask.h"
#include "monster-race/race-resistance-mask.h"
#include "monster/monster-describer.h"
#include "monster/monster-info.h"
#include "monster/monster-status.h"
#include "player-attack/player-attack.h"
#include "player/attack-defense-types.h"
#include "spell-kind/spells-polymorph.h"
#include "spell-kind/spells-sight.h"
#include "spell-kind/spells-teleport.h"
#include "spell-realm/spells-hex.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monrace/monrace-service.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "util/bit-flags-calculator.h"
#include "util/string-processor.h"
#include "view/display-messages.h"

/*!
 * @brief 耐性を判定した種族が、まだその個体の種族なら記録する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @param resistance 覚える耐性
 * @details 変身で個体の種族が変わっていたら、別の種族の記録には書かない
 */
static void learn_judged_resistance(PlayerType *player_ptr, player_attack_type *pa_ptr, MonsterResistanceType resistance)
{
    if (pa_ptr->m_ptr->r_idx != pa_ptr->monrace->idx) {
        return;
    }

    if (!is_original_ap_and_seen(player_ptr, *pa_ptr->m_ptr)) {
        return;
    }

    pa_ptr->m_ptr->get_record().learn_resistance(resistance);
}

/*!
 * @brief 打撃でモンスターを混乱させる処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @param can_resist レベルで抵抗可能ならTRUE、できないならFALSE
 * @details
 * カオス属性や混乱の手
 */
static void attack_confuse(PlayerType *player_ptr, player_attack_type *pa_ptr, bool can_resist = true)
{
    if (player_ptr->special_attack & ATTACK_CONFUSE) {
        player_ptr->special_attack &= ~(ATTACK_CONFUSE);
        msg_print(_("手の輝きがなくなった。", "Your hands stop glowing."));
        DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    }

    auto &monrace = *pa_ptr->monrace;
    if (monrace.resistance_flags.has(MonsterResistanceType::NO_CONF)) {
        learn_judged_resistance(player_ptr, pa_ptr, MonsterResistanceType::NO_CONF);
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), str_upcase_first(pa_ptr->m_name));

    } else if (can_resist && evaluate_percent(monrace.level)) {
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), str_upcase_first(pa_ptr->m_name));
    } else {
        msg_print(_("{}は混乱したようだ。", "{} appears confused."), str_upcase_first(pa_ptr->m_name));
        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(pa_ptr->m_idx, MonsterTimedEffect::CONFUSION, pa_ptr->m_ptr->get_timed_effect(MonsterTimedEffect::CONFUSION) + 10 + randint0(PlayerLevel::get_instance().current()) / 5);
    }
}

/*!
 * @brief 打撃でモンスターを朦朧とさせる処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @param can_resist レベルで抵抗可能ならTRUE、できないならFALSE
 * @details
 * 魔術属性
 */
static void attack_stun(PlayerType *player_ptr, player_attack_type *pa_ptr, bool can_resist = true)
{
    auto &monrace = *pa_ptr->monrace;
    if (monrace.resistance_flags.has(MonsterResistanceType::NO_STUN)) {
        learn_judged_resistance(player_ptr, pa_ptr, MonsterResistanceType::NO_STUN);
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), str_upcase_first(pa_ptr->m_name));
    } else if (can_resist && evaluate_percent(monrace.level)) {
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), str_upcase_first(pa_ptr->m_name));
    } else {
        msg_print(_("{}は朦朧としたようだ。", "{} appears stunned."), str_upcase_first(pa_ptr->m_name));
        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(pa_ptr->m_idx, MonsterTimedEffect::STUN, pa_ptr->m_ptr->get_timed_effect(MonsterTimedEffect::STUN) + 10 + randint0(PlayerLevel::get_instance().current()) / 5);
    }
}

/*!
 * @brief 打撃でモンスターを恐怖させる処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @param can_resist レベルで抵抗可能ならTRUE、できないならFALSE
 * @details
 * 魔術属性
 */
static void attack_scare(PlayerType *player_ptr, player_attack_type *pa_ptr, bool can_resist = true)
{
    auto &monrace = *pa_ptr->monrace;
    if (monrace.resistance_flags.has(MonsterResistanceType::NO_FEAR)) {
        learn_judged_resistance(player_ptr, pa_ptr, MonsterResistanceType::NO_FEAR);
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), str_upcase_first(pa_ptr->m_name));
    } else if (can_resist && evaluate_percent(monrace.level)) {
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), str_upcase_first(pa_ptr->m_name));
    } else {
        msg_print(_("{}は恐怖して逃げ出した！", "{} flees in terror!"), str_upcase_first(pa_ptr->m_name));
        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(pa_ptr->m_idx, MonsterTimedEffect::FEAR, pa_ptr->m_ptr->get_timed_effect(MonsterTimedEffect::FEAR) + 10 + randint0(PlayerLevel::get_instance().current()) / 5);
    }
}

/*!
 * @brief 打撃でモンスターを無力化する処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @details
 * 魔術属性
 */
static void attack_dispel(PlayerType *player_ptr, player_attack_type *pa_ptr)
{
    if (pa_ptr->monrace->ability_flags.has_none_of(RF_ABILITY_ATTACK_MASK) && pa_ptr->monrace->ability_flags.has_none_of(RF_ABILITY_INDIRECT_MASK)) {
        return;
    }

    auto dd = 2;
    if (pa_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::SLOW)) {
        dd += 1;
    }
    if (pa_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::FAST)) {
        dd += 2;
    }
    if (pa_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::INVULNERABILITY)) {
        dd += 3;
    }

    msg_print(_("武器が敵の魔力を吸い取った！", "The weapon drains mana from your enemy!"));
    dispel_monster_status(player_ptr, pa_ptr->m_idx);

    auto sp = Dice::roll(dd, 8);
    player_ptr->csp = std::min(player_ptr->msp, player_ptr->csp + sp);
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::MP);
}

/*!
 * @brief 打撃でモンスターを調査する処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @details
 * 魔術属性
 */
static void attack_probe(PlayerType *player_ptr, player_attack_type *pa_ptr)
{
    msg_print(_("刃が敵を調査した...", "The blade probed your enemy..."));
    msg_erase();
    msg_print(probed_monster_info(player_ptr, *pa_ptr->m_ptr, *pa_ptr->monrace));
    msg_erase();
    const auto mes = MonraceService::probe_lore(pa_ptr->r_idx);
    if (mes) {
        msg_print(*mes);
        msg_erase();
    }
}

/*!
 * @breif カオス武器でのテレポート・アウェイを行うか判定する (抵抗されたら無効)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @return 抵抗されたらTRUE、アウェイされるならFALSE
 */
static bool judge_tereprt_resistance(PlayerType *player_ptr, player_attack_type *pa_ptr)
{
    switch (judge_teleport_resistance(player_ptr, *pa_ptr->m_ptr)) {
    case TeleportResistance::IMMUNE:
        msg_print(_("{}には効果がなかった。", "{} is unaffected!"), str_upcase_first(pa_ptr->m_name));
        return true;
    case TeleportResistance::RESISTED:
        msg_print(_("{}は抵抗力を持っている！", "{} resists!"), str_upcase_first(pa_ptr->m_name));
        return true;
    case TeleportResistance::NONE:
    default:
        return false;
    }
}

/*!
 * @brief カオス武器でのテレポート・アウェイを実行する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @param num 現在の攻撃回数 (テレポートしてしまったら追加攻撃できないのでその補正)
 */
static void attack_teleport_away(PlayerType *player_ptr, player_attack_type *pa_ptr, int *num)
{
    if (judge_tereprt_resistance(player_ptr, pa_ptr)) {
        return;
    }

    msg_print(_("{}は消えた！", "{} disappears!"), str_upcase_first(pa_ptr->m_name));
    teleport_away(player_ptr, pa_ptr->m_idx, 50, TELEPORT_PASSIVE);
    *num = pa_ptr->num_blow + 1;
    *(pa_ptr->mdeath) = true;
}

/*!
 * @brief カオス武器で攻撃対象を変身させる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @param y モンスターのY座標
 * @param x モンスターのX座標
 * @param num 現在の攻撃回数 (対象が消えてしまったら追加攻撃できないのでその補正)
 * @details 変身したモンスターは別の番号へ置き直されるので、対象の番号、参照、種族、名前を取り直す。
 * 変身にも元の種族での置き直しにも失敗すると対象は消えるので、残りの打撃を打ち切る。
 */
static void attack_polymorph(PlayerType *player_ptr, player_attack_type *pa_ptr, POSITION y, POSITION x, int *num)
{
    const auto &monrace = *pa_ptr->monrace;
    if (monrace.kind_flags.has(MonsterKindType::UNIQUE) || monrace.misc_flags.has(MonsterMiscType::QUESTOR) || monrace.resistance_flags.has_any_of(RFR_EFF_RESIST_CHAOS_MASK)) {
        return;
    }

    if (polymorph_monster(player_ptr, y, x)) {
        msg_print(_("{}は変化した！", "{} changes!"), str_upcase_first(pa_ptr->m_name));
        *(pa_ptr->fear) = false;
        pa_ptr->weak = false;
    } else {
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), str_upcase_first(pa_ptr->m_name));
    }

    pa_ptr->m_idx = pa_ptr->g_ptr->m_idx;
    pa_ptr->m_ptr = &player_ptr->current_floor_ptr->m_list[pa_ptr->m_idx];
    if (!pa_ptr->m_ptr->is_valid()) {
        *num = pa_ptr->num_blow + 1;
        *(pa_ptr->mdeath) = true;
        return;
    }

    pa_ptr->r_idx = pa_ptr->m_ptr->r_idx;
    pa_ptr->monrace = pa_ptr->m_ptr->get_monrace_shared();
    angband_strcpy(pa_ptr->m_name, monster_desc(player_ptr, *pa_ptr->m_ptr, 0), sizeof(pa_ptr->m_name));
}

/*!
 * @brief ゴールデンハンマーによるアイテム奪取処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 */
static void attack_golden_hammer(PlayerType *player_ptr, player_attack_type *pa_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    auto &monster = floor.m_list[pa_ptr->m_idx];
    if (monster.hold_o_idx_list.empty()) {
        return;
    }

    auto &item = *floor.o_list[monster.hold_o_idx_list.front()];
    const auto item_name = describe_flavor(player_ptr, item, OD_NAME_ONLY);
    item.held_m_idx = 0;
    item.marked.clear().set(OmType::TOUCHED);
    monster.hold_o_idx_list.pop_front();
    msg_print(_("{}を奪った。", "You snatched {}."), item_name);
    store_item_to_inventory(player_ptr, &item);
}

/*!
 * @brief カオス武器その他でモンスターのステータスを変化させる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pa_ptr 直接攻撃構造体への参照ポインタ
 * @param y モンスターのY座標
 * @param x モンスターのX座標
 * @param num 現在の攻撃回数
 */
void change_monster_stat(PlayerType *player_ptr, player_attack_type *pa_ptr, const POSITION y, const POSITION x, int *num)
{
    auto should_confuse = any_bits(player_ptr->special_attack, ATTACK_CONFUSE);
    should_confuse |= pa_ptr->chaos_effect == CE_CONFUSION;
    should_confuse |= pa_ptr->mode == HISSATSU_CONF;
    should_confuse |= SpellHex(player_ptr).is_spelling_specific(HEX_CONFUSION);
    if (should_confuse) {
        attack_confuse(player_ptr, pa_ptr);
    }

    if (pa_ptr->magical_effect == MagicalBrandEffectType::STUN) {
        attack_stun(player_ptr, pa_ptr, false);
    }

    if (pa_ptr->magical_effect == MagicalBrandEffectType::SCARE) {
        attack_scare(player_ptr, pa_ptr, false);
    }

    if (pa_ptr->magical_effect == MagicalBrandEffectType::DISPELL) {
        attack_dispel(player_ptr, pa_ptr);
    }

    if (pa_ptr->magical_effect == MagicalBrandEffectType::PROBE) {
        attack_probe(player_ptr, pa_ptr);
    }

    if (pa_ptr->chaos_effect == CE_TELE_AWAY) {
        attack_teleport_away(player_ptr, pa_ptr, num);
    }

    if (pa_ptr->chaos_effect == CE_POLYMORPH && (randint1(90) > pa_ptr->m_ptr->get_monrace().level)) {
        attack_polymorph(player_ptr, pa_ptr, y, x, num);
    }

    const auto &item = *player_ptr->inventory[enum2i(INVEN_MAIN_HAND) + pa_ptr->hand];
    if (item.is_specific_artifact(FixedArtifactId::G_HAMMER)) {
        attack_golden_hammer(player_ptr, pa_ptr);
    }
}
