/*!
 * @file main-win-game-start.cpp
 * @date 2026/12/11
 * @author Hourier
 * @brief 端末の準備が済んだ後のゲーム初期化と、進行中かどうか
 */

#include "main-win/main-win-game-start.h"
#include "io/files-util.h"
#include "io/signal-handlers.h"
#include "main-win/commandline-win.h"
#include "main-win/main-win-game-start-plan.h"
#include "main-win/main-win-utils.h"
#include "main/angband-initializer.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/z-term.h"

AngbandSession AngbandSession::instance;

/*!
 * @brief プロセスで唯一の進行状態を返す
 * @return ゲーム、ムービー、メニューを受け付けるか
 */
AngbandSession &AngbandSession::get_instance()
{
    return instance;
}

/*!
 * @brief ゲームの開始後かを返す
 * @return 開始後なら true
 */
bool AngbandSession::game_in_progress() const
{
    return this->playing;
}

/*!
 * @brief ゲームの開始後にする
 */
void AngbandSession::start_game()
{
    this->playing = true;
}

/*!
 * @brief ムービーの再生中かを返す
 * @return 再生中なら true
 */
bool AngbandSession::movie_in_progress() const
{
    return this->watching_movie;
}

/*!
 * @brief ムービーの再生中にする
 */
void AngbandSession::start_movie()
{
    this->watching_movie = true;
}

/*!
 * @brief メニュー操作を受け付けるかを返す
 * @return 受け付けるなら true
 */
bool AngbandSession::accepts_commands() const
{
    return this->commands_accepted;
}

/*!
 * @brief メニュー操作を受け付ける
 */
void AngbandSession::accept_commands()
{
    this->commands_accepted = true;
}

/*!
 * @brief コマンドラインで渡されたセーブファイルを採用する
 * @param savefile_option セーブファイルのパス。空なら戻る
 * @details savefile に書き、ファイルを確認し、ゲームの開始後にする。
 */
static void check_for_save_file(const std::string &savefile_option)
{
    const auto choice = SavefileOption(savefile_option).choice();
    if (choice.kind != SavefileChoiceKind::Adopt) {
        return;
    }

    savefile = choice.path;
    validate_file(savefile);
    AngbandSession::get_instance().start_game();
}

/*!
 * @brief 端末の準備が済んだ後に共通して行うゲームの初期化
 * @param shows_file_menu_prompt [ファイル]メニューの操作を促すメッセージを表示するか否か
 * @details
 * ウィンドウ版とヘッドレス版で共通の手順。TermCenteredOffsetSetterの寿命に
 * 依存するため、メッセージ表示までを1つの関数にまとめている。
 */
void prepare_game_start(const bool shows_file_menu_prompt)
{
    signals_init();
    term_activate(term_screen);
    const TermCenteredOffsetSetter tcos(MAIN_TERM_MIN_COLS, MAIN_TERM_MIN_ROWS);

    init_angband(p_ptr, false);
    AngbandSession::get_instance().accept_commands();

    check_for_save_file(command_line.get_savefile_option());
    const auto prompt = FileMenuPromptPlan(shows_file_menu_prompt).prompt();
    if (prompt.show) {
        prt(prompt.text, prompt.row, prompt.column);
        term_fresh();
    }
}
