/*!
 * @file main-win-game-session.cpp
 * @brief 開始待ち、ゲームの開始、終了
 */

#include "main-win/main-win-game-session.h"
#include "core/game-play.h"
#include "io/files-util.h"
#include "main-win/main-win-startup-plan.h"
#include "main-win/main-win-state.h"
#include "system/player-type-definition.h"
#include "term/z-term.h"
#include "term/z-util.h"
#define NOMINMAX
#include <windows.h>

/*!
 * @brief ユーザーがゲーム開始を選ぶまでメッセージを処理する
 */
void GameSession::wait()
{
    // ユーザーがゲーム開始を選択するまで待つループ
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
        if (StartupWait(game_in_progress, movie_in_progress).finished()) {
            break;
        }
    }
}

/*!
 * @brief ムービー、新規、選択したセーブファイルのどれかを始める
 */
void GameSession::play()
{
    term_flush();
    const auto start = GameStartSelection(movie_in_progress, savefile.empty()).call();
    play_game(p_ptr, start.new_game, start.browsing_movie);
}

/*!
 * @brief 空のメッセージで終了する
 */
void GameSession::finish()
{
    quit("");
}
