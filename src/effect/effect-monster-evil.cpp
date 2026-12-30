/*!
 * @file effect-monster-evil.cpp
 * @brief アンデッドや邪悪なモンスターなどを、飛ばす・恐怖させる・退散させる効果
 */

#include "effect/effect-monster-evil.h"
#include "effect/effect-monster-util.h"
#include "monster/monster-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"

static bool effect_monster_away_resist(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    switch (judge_teleport_resistance(player_ptr, *em_ptr->m_ptr)) {
    case TeleportResistance::IMMUNE:
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        return true;
    case TeleportResistance::RESISTED:
        em_ptr->note = _("には耐性がある！", " resists!");
        return true;
    case TeleportResistance::NONE:
    default:
        return false;
    }
}

ProcessResult effect_monster_away_undead(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::UNDEAD)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    bool resists_tele = effect_monster_away_resist(player_ptr, em_ptr);
    if (!resists_tele) {
        if (em_ptr->seen) {
            em_ptr->obvious = true;
        }
        if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
            em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::UNDEAD);
        }

        em_ptr->do_dist = em_ptr->dam;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_away_evil(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::EVIL)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    bool resists_tele = effect_monster_away_resist(player_ptr, em_ptr);
    if (!resists_tele) {
        if (em_ptr->seen) {
            em_ptr->obvious = true;
        }
        if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
            em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::EVIL);
        }

        em_ptr->do_dist = em_ptr->dam;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_away_all(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    bool resists_tele = effect_monster_away_resist(player_ptr, em_ptr);
    if (!resists_tele) {
        if (em_ptr->seen) {
            em_ptr->obvious = true;
        }

        em_ptr->do_dist = em_ptr->dam;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief アンデッドを恐怖させる効果
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details 恐怖耐性があるか、レベルによる抵抗に成功したモンスターには効かない
 */
ProcessResult effect_monster_turn_undead(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::UNDEAD)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
        em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::UNDEAD);
    }

    em_ptr->do_fear = Dice::roll(3, (em_ptr->dam / 2)) + 1;
    if (em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_FEAR) ||
        em_ptr->monrace->try_saving_throw(em_ptr->dam)) {
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
        em_ptr->do_fear = 0;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief 邪悪なモンスターを恐怖させる効果
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details 恐怖耐性があるか、レベルによる抵抗に成功したモンスターには効かない
 */
ProcessResult effect_monster_turn_evil(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::EVIL)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
        em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::EVIL);
    }

    em_ptr->do_fear = Dice::roll(3, (em_ptr->dam / 2)) + 1;
    if (em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_FEAR) ||
        em_ptr->monrace->try_saving_throw(em_ptr->dam)) {
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
        em_ptr->do_fear = 0;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

/*!
 * @brief モンスターを恐怖させる効果
 * @param em_ptr モンスター効果への参照ポインタ
 * @return 常に PROCESS_CONTINUE
 * @details ユニーク、恐怖耐性を持つモンスター、抵抗に成功したモンスターには効かない
 */
ProcessResult effect_monster_turn_all(EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    em_ptr->do_fear = Dice::roll(3, (em_ptr->dam / 2)) + 1;
    if (em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE) ||
        em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_FEAR) ||
        em_ptr->monrace->try_saving_throw(em_ptr->dam)) {
        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->obvious = false;
        em_ptr->do_fear = 0;
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_disp_undead(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::UNDEAD)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
        em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::UNDEAD);
    }

    em_ptr->note = _("は身震いした。", " shudders.");
    em_ptr->note_dies = _("はドロドロに溶けた！", " dissolves!");
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_disp_evil(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::EVIL)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
        em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::EVIL);
    }

    em_ptr->note = _("は身震いした。", " shudders.");
    em_ptr->note_dies = _("はドロドロに溶けた！", " dissolves!");
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_disp_good(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::GOOD)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
        em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::GOOD);
    }

    em_ptr->note = _("は身震いした。", " shudders.");
    em_ptr->note_dies = _("はドロドロに溶けた！", " dissolves!");
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_disp_living(EffectMonster *em_ptr)
{
    if (!em_ptr->m_ptr->has_living_flag()) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    em_ptr->note = _("は身震いした。", " shudders.");
    em_ptr->note_dies = _("はドロドロに溶けた！", " dissolves!");
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_disp_demon(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->monrace->kind_flags.has_not(MonsterKindType::DEMON)) {
        em_ptr->skipped = true;
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
        em_ptr->m_ptr->get_record().learn_creature_kind(MonsterKindType::DEMON);
    }

    em_ptr->note = _("は身震いした。", " shudders.");
    em_ptr->note_dies = _("はドロドロに溶けた！", " dissolves!");
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_disp_all(EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }

    em_ptr->note = _("は身震いした。", " shudders.");
    em_ptr->note_dies = _("はドロドロに溶けた！", " dissolves!");
    return ProcessResult::PROCESS_CONTINUE;
}
