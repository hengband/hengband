/*!
 * @file melee-util.cpp
 * @brief 近接攻撃の初期化
 */

#include "melee/melee-util.h"
#include "grid/grid.h"
#include "melee/melee-switcher.h"
#include "player/player-view.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"

mam_type *initialize_mam_type(PlayerType *player_ptr, mam_type *mam_ptr, MONSTER_IDX m_idx, MONSTER_IDX t_idx)
{
    mam_ptr->attribute = BlowEffectType::NONE;
    mam_ptr->m_idx = m_idx;
    mam_ptr->t_idx = t_idx;
    mam_ptr->m_ptr = &player_ptr->current_floor_ptr->m_list[m_idx];
    mam_ptr->t_ptr = &player_ptr->current_floor_ptr->m_list[t_idx];
    mam_ptr->damage = 0;
    mam_ptr->see_m = is_seen(player_ptr, *mam_ptr->m_ptr);
    mam_ptr->see_t = is_seen(player_ptr, *mam_ptr->t_ptr);
    mam_ptr->see_either = mam_ptr->see_m || mam_ptr->see_t;
    mam_ptr->y_saver = mam_ptr->t_ptr->fy;
    mam_ptr->x_saver = mam_ptr->t_ptr->fx;
    mam_ptr->explode = false;
    mam_ptr->touched = false;

    const auto &monrace = mam_ptr->m_ptr->get_monrace();
    const auto &monrace_target = mam_ptr->t_ptr->get_monrace();
    mam_ptr->ac = monrace_target.ac;
    mam_ptr->rlev = ((monrace.level >= 1) ? monrace.level : 1);
    mam_ptr->blinked = false;
    mam_ptr->do_silly_attack = (one_in_(2) && player_ptr->effects()->hallucination().is_active());
    mam_ptr->power = 0;
    mam_ptr->obvious = false;
    mam_ptr->known = (mam_ptr->m_ptr->cdis <= MAX_PLAYER_SIGHT) || (mam_ptr->t_ptr->cdis <= MAX_PLAYER_SIGHT);
    mam_ptr->fear = false;
    mam_ptr->dead = false;
    return mam_ptr;
}
