/*!
 * @file poison-resistance-checker.cpp
 * @brief プレイヤーに毒が効くかを決める耐性の判定
 */

#include "status/poison-resistance-checker.h"
#include "player/player-status-flags.h"
#include "status/element-resistance.h"

/*!
 * @brief 永続か一時的な毒耐性を持っているかを返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return どちらか一方でも持っていればtrue
 */
bool PoisonResistanceChecker::has_resistance(PlayerType *player_ptr)
{
    return (has_resist_pois(player_ptr) != 0) || is_oppose_pois(player_ptr);
}
