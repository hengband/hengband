#pragma once
/*!
 * @file sound-of-music.h
 * @brief BGM及び効果音のterm出力処理ヘッダ
 */

#include "term/terminal-request.h"
#include <vector>

extern bool has_monster_music;

enum class SoundKind;
class PlayerType;
void bell();
void sound(SoundKind sk);
void play_music(TerminalRequest tr, int num);
void select_floor_music(PlayerType *player_ptr);
void select_monster_music(PlayerType *player_ptr, const std::vector<short> &monster_list);
