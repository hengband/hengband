/*!
 * @file main-win-headless.cpp
 * @brief --headless の有無を調べ、ウィンドウを作らずにゲームを始める
 */

#include "main-win/main-win-headless.h"
#include "bot/bot-control-server.h"
#include "core/game-play.h"
#include "headless-term/headless-term.h"
#include "io/files-util.h"
#include "main-win/commandline-win.h"
#include "main-win/main-win-game-start.h"
#include "main-win/main-win-init-stuff.h"
#include "main-win/main-win-utils.h"
#include "system/player-type-definition.h"
#include "term/z-util.h"
#include <string_view>
#include <vector>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief コマンドライン全体を軽く走査し、--headless の指定があるかどうかだけを調べる
 * @details
 * is_already_running()のチェックはcommand_line.handle()（ひいてはarg_headlessの確定）より
 * 前にあるため、多重起動時の応答（ダイアログを出すかどうか）を分岐するには、フルの
 * オプション解釈を待たずに--headlessの有無だけを知る必要がある。値の妥当性検証は行わず、
 * 通常どおりcommand_line.handle()内のparse_runtime_option()に委ねる。
 */
bool is_headless_launch_requested()
{
    auto argc = 0;
    auto *argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
    if (argv == nullptr) {
        return false;
    }

    std::vector<std::wstring_view> arguments;
    for (auto i = 0; i < argc; ++i) {
        arguments.emplace_back(argv[i]);
    }
    const HeadlessLaunchRequest request(arguments);
    const auto found = request.requested();
    ::LocalFree(argv);
    return found;
}

/*!
 * @brief ヘッドレス端末でゲームを実行する
 * @return 正常に開始した場合0、端末の初期化に失敗した場合1
 * @details
 * ウィンドウもメッセージループも作らず、直ちにゲームを開始する。
 * plog/quit/coreの出力先はinit_headless_term()が標準エラー出力へ差し替えるため、
 * ここでは設定しない。
 *
 * ウィンドウ版と異なり[ファイル]メニューを経由しないため、開始するゲームは
 * コマンドラインで渡されたセーブファイルの有無で決まる。
 */
int run_headless_game()
{
    // init_headless_term()が差し替えるplog()の出力先を確保する
    attach_console();
    init_stuff();

    // init_stuff()が設定したANGBAND_SYSはinit_headless_term()が上書きする
    if (init_headless_term() != 0) {
        return 1;
    }

    init_bot_control_server();
    prepare_game_start(false);
    play_game(p_ptr, savefile.empty(), false);
    quit("");
    return 0;
}
