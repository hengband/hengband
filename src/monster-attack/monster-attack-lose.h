/*!
 * @file monster-attack-lose.h
 * @brief 病気や能力低下を与えるモンスターの打撃の処理
 */

#pragma once

class MonsterAttackPlayer;
class PlayerType;
void calc_blow_disease(PlayerType *player_ptr, MonsterAttackPlayer *monap_ptr);
void calc_blow_lose_stat(PlayerType *player_ptr, MonsterAttackPlayer *monap_ptr, int stat);
void calc_blow_lose_all(PlayerType *player_ptr, MonsterAttackPlayer *monap_ptr);
