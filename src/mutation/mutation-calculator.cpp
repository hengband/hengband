/*!
 * @file mutation-calculator.cpp
 * @brief 突然変異の各種計算 / Calculations for mutation
 */

#include "mutation/mutation-calculator.h"
#include "mutation/mutation-flag-types.h"
#include "player-base/player-race.h"
#include "system/player-type-definition.h"

/*!
 * @brief 現在プレイヤー得ている突然変異の数を返す。
 * @return 現在得ている突然変異の数
 */
static int count_mutations(PlayerType *player_ptr)
{
    return player_ptr->muta.count();
}

/*!
 * @brief 突然変異による自然回復ペナルティをパーセント値で返す /
 * Return the modifier to the regeneration rate (in percent)
 * @return ペナルティ修正(%)
 * @details
 * Beastman get 10 "free" mutations and only 5% decrease per additional mutation.
 * Max 90% decrease in regeneration speed.
 */
int calc_mutant_regenerate_mod(PlayerType *player_ptr)
{
    int regen;
    int mod = 10;
    int count = count_mutations(player_ptr);
    if (player_ptr->ppersonality == PERSONALITY_LUCKY) {
        count--;
    }

    if (PlayerRace(player_ptr).equals(PlayerRaceType::BEASTMAN)) {
        count -= 10;
        mod = 5;
    }

    if (count <= 0) {
        return 100;
    }

    regen = 100 - count * mod;
    if (regen < 10) {
        regen = 10;
    }

    return regen;
}
