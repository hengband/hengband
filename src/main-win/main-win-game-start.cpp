/*!
 * @file main-win-game-start.cpp
 * @brief 端末の準備が済んだ後のゲーム初期化
 */

#include "main-win/main-win-game-start.h"
#include "io/files-util.h"
#include "io/signal-handlers.h"
#include "locale/language-switcher.h"
#include "main-win/commandline-win.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-utils.h"
#include "main/angband-initializer.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/z-term.h"

/*!
 * @brief コマンドラインで渡されたセーブファイルを採用する
 * @param savefile_option セーブファイルのパス。空なら戻る
 * @details savefile に書き、ファイルを確認し、ゲームの開始後にする。
 */
static void check_for_save_file(const std::string &savefile_option)
{
    if (savefile_option.empty()) {
        return;
    }

    savefile = savefile_option;
    validate_file(savefile);
    game_in_progress = true;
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
    initialized = true;

    check_for_save_file(command_line.get_savefile_option());
    if (shows_file_menu_prompt) {
        prt(_("[ファイル] メニューの [新規] または [開く] を選択してください。", "[Choose 'New' or 'Open' from the 'File' menu]"), 23, _(8, 17));
        term_fresh();
    }
}
