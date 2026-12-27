/*!
 * @file blood-sucking-processor.h
 * @brief 吸血処理の定義
 */

#pragma once

struct player_attack_type;
class PlayerType;
void decide_blood_sucking(PlayerType *player_ptr, player_attack_type *pa_ptr);
void decide_exorcism(PlayerType *player_ptr, player_attack_type *pa_ptr);
void decide_reaper_hand(PlayerType *player_ptr, player_attack_type *pa_ptr);
void calc_drain(player_attack_type *pa_ptr);
void process_drain(PlayerType *player_ptr, player_attack_type *pa_ptr, const bool is_human, bool *drain_msg);
