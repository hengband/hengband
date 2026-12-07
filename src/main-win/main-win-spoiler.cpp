/*!
 * @file main-win-spoiler.cpp
 * @brief 全スポイラーを出力して終了する
 */

#include "main-win/main-win-spoiler.h"
#include "main-win/main-win-init-stuff.h"
#include "main/angband-initializer.h"
#include "system/player-type-definition.h"
#include "term/z-util.h"
#include "wizard/spoiler-util.h"
#include "wizard/wizard-spoiler.h"
#include <cstdio>
#include <iostream>

/*!
 * @brief 全スポイラー出力を行う
 * Create Spoiler files
 * @details スポイラー出力処理の成功、失敗に関わらずプロセスを終了する。
 */
void create_debug_spoiler()
{
    init_stuff();
    init_angband(p_ptr, true);

    // デバッグコンソールは std::cout だけを繋ぐ。成功はその経路で出す。
    // 失敗は標準エラーへ出す。fmt::print() はコンソールが無いと例外になるので使わない。
    switch (output_all_spoilers()) {
    case SpoilerOutputResultType::SUCCESSFUL:
        std::cout << "Successfully created a spoiler file." << std::flush;
        break;
    case SpoilerOutputResultType::FILE_OPEN_FAILED:
        std::fputs("Cannot create spoiler file.", stderr);
        break;
    case SpoilerOutputResultType::FILE_CLOSE_FAILED:
        std::fputs("Cannot close spoiler file.", stderr);
        break;
    default:
        break;
    }

    quit("");
}
