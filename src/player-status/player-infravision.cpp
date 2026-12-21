#include "player-status/player-infravision.h"
#include "mind/snatcher.h"
#include "mutation/mutation-flag-types.h"
#include "player-base/player-race.h"
#include "player-info/mimic-info-table.h"
#include "player-info/race-types.h"
#include "player/race-info-table.h"
#include "system/player-type-definition.h"
#include "util/enum-converter.h"

PlayerInfravision::PlayerInfravision(PlayerType *player_ptr)
    : PlayerStatusBase(player_ptr)
{
}

/*
 * @brief 赤外線視力 - 初期値、下限、上限
 */
void PlayerInfravision::set_locals()
{
    this->default_value = 0;
    this->min_value = 0;
    this->max_value = 20;
    this->tr_flag = TR_INFRA;
    this->tr_bad_flag = TR_INFRA;
}

/*!
 * @brief 赤外線視力計算 - 種族
 * @return 赤外線視力の増分
 * @details
 * * 種族による加算
 */
int16_t PlayerInfravision::race_bonus()
{
    auto bonus = PlayerRace(this->player_ptr).get_info()->infra;
    if (Snatcher(this->player_ptr).is_snatcher()) {
        bonus += Snatcher(this->player_ptr).get_infravision_bonus();
    }

    return bonus;
}

/*!
 * @brief 赤外線視力計算 - 変異
 * @return 赤外線視力の増分
 * @details
 * * 変異MUT3_INFRAVISによる加算(+3)
 */
int16_t PlayerInfravision::mutation_bonus()
{
    int16_t bonus = 0;
    if (this->player_ptr->muta.has(PlayerMutationType::INFRAVIS)) {
        bonus += 3;
    }

    return bonus;
}

/*!
 * @brief 赤外線視力計算 - 一時効果
 * @return 赤外線視力の増分
 * @details
 * * 魔法効果tim_infraによる加算(+3)
 */
int16_t PlayerInfravision::time_effect_bonus()
{
    int16_t bonus = 0;
    if (this->player_ptr->tim_infra) {
        bonus += 3;
    }

    return bonus;
}
