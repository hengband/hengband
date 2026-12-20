#include "effect/effect-monster-spirit.h"
#include "effect/effect-monster-util.h"
#include "hpmp/hp-mp-processor.h"
#include "monster-race/race-ability-mask.h"
#include "monster/monster-describer.h"
#include "monster/monster-info.h"
#include "monster/monster-status.h"
#include "monster/monster-util.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "util/string-processor.h"
#include "view/display-messages.h"

ProcessResult effect_monster_drain_mana(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }
    auto ability_flags = em_ptr->monrace->ability_flags;
    bool has_mana = ability_flags.reset(RF_ABILITY_NOMAGIC_MASK).any();
    if (!has_mana) {
        if (em_ptr->see_s_msg) {
            msg_print(_("{}には効果がなかった。", "{} is unaffected."), em_ptr->m_name);
        }

        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (!em_ptr->is_monster()) {
        msg_print(_("{}から精神エネルギーを吸いとった。", "You draw psychic energy from {}."), em_ptr->m_name);
        (void)hp_player(player_ptr, em_ptr->dam);
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    if (em_ptr->m_caster_ptr->hp >= em_ptr->m_caster_ptr->maxhp) {
        em_ptr->dam = 0;
        return ProcessResult::PROCESS_CONTINUE;
    }

    heal_monster(em_ptr->src_idx, *em_ptr->m_caster_ptr, em_ptr->dam);

    if (em_ptr->see_s_msg) {
        angband_strcpy(em_ptr->killer, monster_desc(player_ptr, *em_ptr->m_caster_ptr, 0), sizeof(em_ptr->killer));
        msg_print(_("{}は気分が良さそうだ。", "{} appears healthier."), str_upcase_first(em_ptr->killer));
    }

    em_ptr->dam = 0;
    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_mind_blast(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }
    if (em_ptr->is_player()) {
        msg_print(_("{}をじっと睨んだ。", "You gaze intently at {}."), em_ptr->m_name);
    }

    bool has_immute = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_immute |= em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_CONF);
    has_immute |= em_ptr->monrace->try_saving_throw(em_ptr->caster_lev);

    auto &record = em_ptr->m_ptr->get_record();
    if (has_immute) {
        if (em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_CONF)) {
            if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
                record.learn_resistance(MonsterResistanceType::NO_CONF);
            }
        }

        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->dam = 0;
    } else if (em_ptr->monrace->misc_flags.has(MonsterMiscType::EMPTY_MIND)) {
        if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
            record.learn_other_trait(MonsterMiscType::EMPTY_MIND);
        }
        em_ptr->note = _("には完全な耐性がある！", " is immune.");
        em_ptr->dam = 0;
    } else if (em_ptr->monrace->misc_flags.has(MonsterMiscType::WEIRD_MIND)) {
        if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
            record.learn_other_trait(MonsterMiscType::WEIRD_MIND);
        }
        em_ptr->note = _("には耐性がある。", " resists.");
        em_ptr->dam /= 3;
    } else {
        em_ptr->note = _("は精神攻撃を食らった。", " is blasted by psionic energy.");
        em_ptr->note_dies = _("の精神は崩壊し、肉体は抜け殻となった。", " collapses, a mindless husk.");

        if (em_ptr->is_monster()) {
            em_ptr->do_conf = randint0(4) + 4;
        } else {
            em_ptr->do_conf = randint0(8) + 8;
        }
    }

    return ProcessResult::PROCESS_CONTINUE;
}

ProcessResult effect_monster_brain_smash(PlayerType *player_ptr, EffectMonster *em_ptr)
{
    if (em_ptr->seen) {
        em_ptr->obvious = true;
    }
    if (em_ptr->is_player()) {
        msg_print(_("{}をじっと睨んだ。", "You gaze intently at {}."), em_ptr->m_name);
    }

    bool has_immute = em_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE);
    has_immute |= em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_CONF);
    has_immute |= em_ptr->monrace->try_saving_throw(em_ptr->caster_lev);

    auto &record = em_ptr->m_ptr->get_record();
    if (has_immute) {
        if (em_ptr->monrace->resistance_flags.has(MonsterResistanceType::NO_CONF)) {
            if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
                record.learn_resistance(MonsterResistanceType::NO_CONF);
            }
        }

        em_ptr->note = _("には効果がなかった。", " is unaffected.");
        em_ptr->dam = 0;
    } else if (em_ptr->monrace->misc_flags.has(MonsterMiscType::EMPTY_MIND)) {
        if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
            record.learn_other_trait(MonsterMiscType::EMPTY_MIND);
        }

        em_ptr->note = _("には完全な耐性がある！", " is immune.");
        em_ptr->dam = 0;
    } else if (em_ptr->monrace->misc_flags.has(MonsterMiscType::WEIRD_MIND)) {
        if (is_original_ap_and_seen(player_ptr, *em_ptr->m_ptr)) {
            record.learn_other_trait(MonsterMiscType::WEIRD_MIND);
        }

        em_ptr->note = _("には耐性がある！", " resists!");
        em_ptr->dam /= 3;
    } else {
        em_ptr->note = _("は精神攻撃を食らった。", " is blasted by psionic energy.");
        em_ptr->note_dies = _("の精神は崩壊し、肉体は抜け殻となった。", " collapses, a mindless husk.");
        if (em_ptr->is_monster()) {
            em_ptr->do_conf = randint0(4) + 4;
            em_ptr->do_stun = randint0(4) + 4;
        } else {
            em_ptr->do_conf = randint0(8) + 8;
            em_ptr->do_stun = randint0(8) + 8;
        }

        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(em_ptr->g_ptr->m_idx, MonsterTimedEffect::SLOW, em_ptr->m_ptr->get_timed_effect(MonsterTimedEffect::SLOW) + 10);
    }

    return ProcessResult::PROCESS_CONTINUE;
}
