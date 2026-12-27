/*!
 * @file blue-magic-util.cpp
 * @brief 青魔法の構造体、初期化処理定義
 */

#include "blue-magic/blue-magic-util.h"
#include "monster-floor/place-monster-types.h"
#include "system/player/player-level.h"

/*!
 * @brief 青魔法の発動に使う値を埋める
 * @param bmc_ptr 埋める構造体
 * @param spell 発動するモンスター魔法
 * @param success 成功した詠唱ならば true
 * @return bmc_ptr
 * @details 換算レベルは今のプレイヤーレベルから取る。成功しなかったとき、または換算レベルに対する乱数が低いときは、ユニークの生成を許す。
 */
bmc_type *initialize_blue_magic_type(bmc_type *bmc_ptr, MonsterAbilityType spell, const bool success)
{
    const auto player_level = PlayerLevel::get_instance().current();
    bmc_ptr->spell = spell;
    bmc_ptr->plev = PlayerLevel::get_instance().pseudo_monster_level();
    bmc_ptr->summon_lev = player_level * 2 / 3 + randint1(player_level / 2);
    bmc_ptr->pet = success; // read-only.
    bmc_ptr->no_trump = false;
    bmc_ptr->p_mode = bmc_ptr->pet ? PM_FORCE_PET : PM_NO_PET;
    bmc_ptr->u_mode = 0L;
    bmc_ptr->g_mode = bmc_ptr->pet ? 0 : PM_ALLOW_GROUP;
    if (!success || (randint1(50 + bmc_ptr->plev) < bmc_ptr->plev / 10)) {
        bmc_ptr->u_mode = PM_ALLOW_UNIQUE;
    }

    return bmc_ptr;
}
