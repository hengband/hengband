#pragma once
/*!
 * @file main-win-state.h
 * @brief Windows版で main-win.cpp とほかの翻訳単位が共有する状態
 */

#include "main-win/main-win-term.h"
#include "term/gameterm.h"

extern term_data data[MAX_TERM_DATA]; //!< 各ターミナルの状態
