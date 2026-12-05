#pragma once
/*!
 * @file main-win-plog-quit.h
 * @brief ウィンドウ初期化後の警告表示と終了処理
 */

#include <string_view>

void hook_plog(std::string_view str);
void hook_quit(std::string_view str);
