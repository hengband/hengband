#pragma once
/*!
 * @file main-win-headless.h
 * @brief --headless の有無を調べ、ウィンドウを作らずにゲームを始める
 */

bool is_headless_launch_requested();
int run_headless_game();
