/*!
 * @file effect-monster-oldies.cpp
 * @brief 変身・分裂・加速・減速・睡眠・混乱・朦朧など、古くからある魔法のモンスターへの効果
 */

#include "effect/effect-monster-oldies.h"
#include "avatar/avatar.h"
#include "effect/effect-monster-util.h"
#include "monster-floor/monster-generator.h"
#include "monster/monster-info.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "tracking/health-bar-tracker.h"
#include "util/string-processor.h"
#include "view/display-messages.h"

/*!
 * @brief モンスターを変身させる効果
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details ユニーク、クエストの対象、抵抗に成功したモンスターには効かない
 */
ProcessResult effect_monster_old_poly(EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }
    em_ptr->do_polymorph = true;

    bool has_resistance = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_resistance |= em_ptr->monrace->misc_flags.has(MonsterMiscType::QUESTOR);
    has_resistance |= em_ptr->monrace->try_saving_throw(em_ptr->dam);

    if (has_resistance) {
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->do_polymorph = false;
        em_ptr->obvious = false;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_old_clone(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    auto has_resistance = (player_ptr->current_floor_ptr->inside_arena);
    has_resistance |= em_ptr->m_ptr->is_pet();
    has_resistance |= em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_resistance |= em_ptr->monrace->misc_flags.has(MonsterMiscType::QUESTOR);
    has_resistance |= em_ptr->monrace->population_flags.has_any_of({ MonsterPopulationType::NAZGUL, MonsterPopulationType::ONLY_ONE, MonsterPopulationType::BUNBUN_STRIKER });

    if (has_resistance) {
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    em_ptr->m_ptr->hp = em_ptr->m_ptr->maxhp;
    if (multiply_monster(player_ptr, em_ptr->g_ptr->m_idx, true, 0L)) {
        em_ptr->note = _("が分裂した！", " spawns!");
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_star_heal(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    (void)player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::SLEEP, 0);

    if (em_ptr->m_ptr->maxhp < em_ptr->m_ptr->max_maxhp) {
        if (em_ptr->seen_msg) {
            msg_print(_("{}の強さが戻った。", "{} recovers {} vitality."), str_upcase_first(em_ptr->m_name), em_ptr->m_poss);
        }
        em_ptr->m_ptr->maxhp = em_ptr->m_ptr->max_maxhp;
    }

    if (!em_ptr->dam) {
        HealthBarTracker::get_instance().set_flags_if_shown(em_ptr->g_ptr->m_idx, *em_ptr->m_ptr);

        return ProcessResult::PROCESS_FALSE;
    }

    effect_monster_old_heal(player_ptr, em_ptr);
    return ProcessResult::PROCESS_TRUE;
}

// who == 0ならばプレイヤーなので、それの判定.
static void effect_monster_old_heal_check_player(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->is_monster()) {
        return;
    }

    chg_virtue(player_ptr, Virtue::VITALITY, 1);
    if (em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE)) {
        chg_virtue(player_ptr, Virtue::INDIVIDUALISM, 1);
    }

    if (em_ptr->m_ptr->is_friendly()) {
        chg_virtue(player_ptr, Virtue::HONOUR, 1);
    } else if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::EVIL)) {
        if (em_ptr->monrace->kind_flags.has(MonsterKindType::GOOD)) {
            chg_virtue(player_ptr, Virtue::COMPASSION, 2);
        } else {
            chg_virtue(player_ptr, Virtue::COMPASSION, 1);
        }
    }

    if (em_ptr->monrace->kind_flags.has(MonsterKindType::ANIMAL)) {
        chg_virtue(player_ptr, Virtue::NATURE, 1);
    }
}

static void effect_monster_old_heal_recovery(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::STUN)) {
        if (em_ptr->seen_msg) {
            msg_print(_("{}は朦朧状態から立ち直った。", "{} is no longer stunned."), str_upcase_first(em_ptr->m_name));
        }

        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::STUN, 0);
    }

    if (em_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::CONFUSION)) {
        if (em_ptr->seen_msg) {
            msg_print(_("{}は混乱から立ち直った。", "{} is no longer confused."), str_upcase_first(em_ptr->m_name));
        }

        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::CONFUSION, 0);
    }

    if (em_ptr->m_ptr->has_timed_effect(MonsterTimedEffect::FEAR)) {
        if (em_ptr->seen_msg) {
            msg_print(_("{}は勇気を取り戻した。", "{} recovers {} courage."), str_upcase_first(em_ptr->m_name), em_ptr->m_poss);
        }

        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::FEAR, 0);
    }
}

ProcessResult effect_monster_old_heal(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    /* Wake up */
    (void)player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::SLEEP, 0);
    effect_monster_old_heal_recovery(player_ptr, em_ptr);
    if (em_ptr->m_ptr->hp < MONSTER_MAXHP) {
        em_ptr->m_ptr->hp += em_ptr->dam;
    }
    if (em_ptr->m_ptr->hp > em_ptr->m_ptr->maxhp) {
        em_ptr->m_ptr->hp = em_ptr->m_ptr->maxhp;
    }

    effect_monster_old_heal_check_player(player_ptr, em_ptr);
    if (em_ptr->m_ptr->r_idx == MonraceId::LEPER) {
        em_ptr->heal_leper = true;
        if (em_ptr->is_player()) {
            chg_virtue(player_ptr, Virtue::COMPASSION, 5);
        }
    }

    HealthBarTracker::get_instance().set_flags_if_shown(em_ptr->g_ptr->m_idx, *em_ptr->m_ptr);

    em_ptr->note = _("は体力を回復したようだ。", " looks healthier.");
    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_old_speed(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    if (player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::FAST, em_ptr->m_ptr->get_timed_effect(MonsterTimedEffect::FAST) + 100)) {
        em_ptr->note = _("の動きが速くなった。", " starts moving faster.");
    }

    if (em_ptr->is_player()) {
        if (em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE)) {
            chg_virtue(player_ptr, Virtue::INDIVIDUALISM, 1);
        }
        if (em_ptr->m_ptr->is_friendly()) {
            chg_virtue(player_ptr, Virtue::HONOUR, 1);
        }
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief モンスターを減速させる効果
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details ユニークと、抵抗に成功したモンスターには効かない
 */
ProcessResult effect_monster_old_slow(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    bool has_resistance = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_resistance |= em_ptr->monrace->try_saving_throw(em_ptr->dam);

    if (has_resistance) {
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::SLOW, em_ptr->m_ptr->get_timed_effect(MonsterTimedEffect::SLOW) + 50)) {
        em_ptr->note = _("の動きが遅くなった。", " starts moving slower.");
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief モンスターを眠らせる効果
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details ユニーク、睡眠耐性を持つモンスター、抵抗に成功したモンスターには効かない
 * @todo 「ユニークは (魔法では)常に眠らない」はMonsterRaceDefinitionの趣旨に反すると思われる
 * 眠る確率を半分にするとかしておいた方が良さそう
 */
ProcessResult effect_monster_old_sleep(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    bool has_resistance = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_resistance |= em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_SLEEP);
    has_resistance |= em_ptr->monrace->try_saving_throw(em_ptr->dam);

    if (has_resistance) {
        if (em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_SLEEP)) {
            if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
                em_ptr->m_ptr->get_record().learn_resistance(MonsterResistanceType::NO_SLEEP);
            }
        }

        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
    } else {
        em_ptr->note = _("は眠り込んでしまった！", " falls asleep!");
        em_ptr->do_sleep = 500;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief モンスターを混乱させる効果
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details ユニーク、混乱耐性を持つモンスター、抵抗に成功したモンスターには効かない
 * @todo 「ユニークは (魔法では)常に混乱しない」はMonsterRaceDefinitionの趣旨に反すると思われる
 * 混乱する確率を半分にするとかしておいた方が良さそう
 */
ProcessResult effect_monster_old_conf(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    em_ptr->do_conf = Dice::roll(3, (em_ptr->dam / 2)) + 1;

    bool has_resistance = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_resistance |= em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_CONF);
    has_resistance |= em_ptr->monrace->try_saving_throw(em_ptr->dam);
    if (has_resistance) {
        if (em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_CONF)) {
            if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
                em_ptr->m_ptr->get_record().learn_resistance(MonsterResistanceType::NO_CONF);
            }
        }

        em_ptr->do_conf = 0;
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief モンスターを動けなくする効果
 * @param em_ptr モンスター効果への参照ポインタ
 * @param to_evil 邪悪なモンスターだけに効くなら true
 * @return 常に PROCESS_CONTINUE
 * @details ユニークと、抵抗に成功したモンスターには効かない
 */
ProcessResult effect_monster_stasis(EffectMonster *em_ptr, bool to_evil)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    bool has_resistance = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_resistance |= em_ptr->monrace->try_saving_throw(em_ptr->dam);
    if (to_evil) {
        has_resistance |= em_ptr->monrace->kind_flags.has_not(MonsterKindType::EVIL);
    }

    if (has_resistance) {
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
    } else {
        em_ptr->note = _("は動けなくなった！", " is suspended!");
        em_ptr->do_sleep = 500;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief モンスターを朦朧とさせる効果
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details ユニークと、抵抗に成功したモンスターには効かない
 */
ProcessResult effect_monster_stun(EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    em_ptr->do_stun = Dice::roll((em_ptr->caster_lev / 20) + 3, (em_ptr->dam)) + 1;

    bool has_resistance = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_resistance |= em_ptr->monrace->try_saving_throw(em_ptr->dam);
    if (has_resistance) {
        em_ptr->do_stun = 0;
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}
