#pragma once
/*!
 * @file main-win-menu.h
 * @brief Windows版のメニュー表示とメニューコマンド
 * @details windows.h はここには置かない。
 */

class PlayerType;

void setup_menus();
void process_menus(PlayerType *player_ptr, int wCmd);
