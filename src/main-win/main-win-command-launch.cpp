/*!
 * @file main-win-command-launch.cpp
 * @brief コマンドラインを解釈し、ヘッドレスならゲームを始める
 */

#include "main-win/main-win-command-launch.h"
#include "game-option/runtime-arguments.h"
#include "main-win/commandline-win.h"
#include "main-win/main-win-headless.h"

/*!
 * @brief コマンドラインを解釈し、ヘッドレスならゲームを始める
 * @return ヘッドレス起動の終了コード。ウィンドウを作るときは空
 */
tl::optional<int> CommandLaunch::start()
{
    // handle()は--output-spoilersの処理でinit_angband()まで走らせ得るため、多重起動チェックの後に呼ぶ
    command_line.handle();
    if (arg_headless) {
        return run_headless_game();
    }

    return tl::nullopt;
}
