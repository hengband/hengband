/*!
 * @file main-win-wndproc.cpp
 * @date 2026/12/11
 * @author Hourier
 * @brief Windows版のウィンドウ手続き
 * @details メッセージの振り分けと、終了の実行を行う。キー、選択、寸法、描画は別の型に置く。
 */

#include "main-win/main-win-wndproc.h"
#include "core/player-processor.h"
#include "core/special-internal-keys.h"
#include "game-option/runtime-arguments.h"
#include "io/signal-handlers.h"
#include "io/write-diary.h"
#include "locale/language-switcher.h"
#include "main-win/main-win-game-start.h"
#include "main-win/main-win-menu.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-window-frame.h"
#include "main-win/main-win-window-input.h"
#include "main-win/main-win-wndproc-decision.h"
#include "save/save.h"
#include "system/angband-system.h"
#include "system/floor/floor-info.h"
#include "system/player-type-definition.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include "view/display-messages.h"
#include "world/world.h"

term_data *my_td; //!< Hack -- global "window creation" pointer

namespace {

/*!
 * @brief ウィンドウメッセージを、ゲームのイベント待ちへ渡す
 */
class WindowMessagePump {
public:
    static int take(int wait);
    static int flush();
};

/*!
 * @brief メッセージを少なくとも 1 つ処理する
 * @param wait 真のときは、メッセージが来るまで待つ
 * @return 待たない場合に保留が無ければ 1。処理したとき、または待ったあとは 0
 * @details main-gcu.cpp・main-x11.cpp・main-cap.cpp の TERM_XTRA_EVENT と同じ約束である。
 */
int WindowMessagePump::take(const int wait)
{
    MSG msg;
    if (wait) {
        if (GetMessage(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        return 0;
    }

    if (!PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        return 1;
    }

    TranslateMessage(&msg);
    DispatchMessage(&msg);
    return 0;
}

/*!
 * @brief 保留中のメッセージをすべて処理する
 * @return 常に 0
 */
int WindowMessagePump::flush()
{
    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}

/*!
 * @brief ウィンドウを閉じる判断を、終了と緊急セーブとして実行する
 */
class GameWindowShutdown {
public:
    static void quit();
    static void refuse();
    static void request_quit_key();
    static void panic_save();
};

/*!
 * @brief セーブせずにゲームを終える
 */
void GameWindowShutdown::quit()
{
    ::quit("");
}

/*!
 * @brief 今は終了できないことを知らせる
 */
void GameWindowShutdown::refuse()
{
    plog(_("今は終了できません。", "You may not do that right now."));
}

/*!
 * @brief 照明を忘れ、ゲームへ終了キーを渡す
 */
void GameWindowShutdown::request_quit_key()
{
    msg_flag = false;
    auto &floor = *p_ptr->current_floor_ptr;
    floor.forget_lite();
    floor.forget_view();
    floor.forget_mon_lite();
    term_key_push(SPECIAL_KEY_QUIT);
}

/*!
 * @brief 緊急セーブをしてからゲームを終える
 */
void GameWindowShutdown::panic_save()
{
    msg_flag = false;
    if (p_ptr->chp < 0) {
        p_ptr->is_dead = false;
    }
    exe_write_diary(*p_ptr->current_floor_ptr, DiaryKind::GAMESTART, 0, _("----ゲーム中断----", "---- Save and Exit Game ----"));
    AngbandSystem::get_instance().set_panic_save(true);
    signals_ignore_tstp();
    p_ptr->died_from = _("(緊急セーブ)", "(panic save)");
    (void)save_player(p_ptr);
    ::quit("");
}

/*!
 * @brief メインウィンドウのメッセージを、役割ごとの型へ振り分ける
 */
class MainWindowProcedure {
public:
    static LRESULT dispatch(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

private:
    static LRESULT on_close();
    static LRESULT on_end_session();
};

/*!
 * @brief メインウィンドウを閉じる
 * @return メッセージを処理した
 */
LRESULT MainWindowProcedure::on_close()
{
    const GameWindowClose choice(AngbandSession::get_instance().game_in_progress(), AngbandWorld::get_instance().character_generated);
    switch (choice.close(can_save)) {
    case WindowCloseAction::QUIT_NOW:
        GameWindowShutdown::quit();
        return 0;
    case WindowCloseAction::REFUSE:
        GameWindowShutdown::refuse();
        return 0;
    case WindowCloseAction::REQUEST_QUIT_KEY:
        GameWindowShutdown::request_quit_key();
        return 0;
    }
    return 0;
}

/*!
 * @brief セッションの終了を、終了か緊急セーブにする
 * @return メッセージを処理した
 */
LRESULT MainWindowProcedure::on_end_session()
{
    const GameWindowClose choice(AngbandSession::get_instance().game_in_progress(), AngbandWorld::get_instance().character_generated);
    switch (choice.end_session()) {
    case SessionEndAction::QUIT_NOW:
        GameWindowShutdown::quit();
        return 0;
    case SessionEndAction::PANIC_SAVE:
        GameWindowShutdown::panic_save();
        return 0;
    }
    return 0;
}

/*!
 * @brief メインウィンドウのメッセージを処理する
 * @param hwnd メッセージを受け取ったウィンドウ
 * @param message ウィンドウメッセージ
 * @param wparam メッセージの WPARAM
 * @param lparam メッセージの LPARAM
 * @return 処理結果。振り分けないメッセージは既定の手続きへ渡す
 */
LRESULT MainWindowProcedure::dispatch(const HWND hwnd, const UINT message, const WPARAM wparam, const LPARAM lparam)
{
    auto *td = (term_data *)GetWindowLong(hwnd, 0);
    WindowMusicFocus::apply(hwnd, message, wparam);
    if (WindowResizeAction::apply(td, message, wparam, lparam)) {
        return 0;
    }

    switch (message) {
    case WM_NCCREATE:
        SetWindowLong(hwnd, 0, (LONG)my_td);
        break;
    case WM_CREATE:
        AngbandMusic::get_instance().setup_mci(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        WindowPaint::paint(hwnd, td, true);
        return 0;
    case MM_MCINOTIFY:
        AngbandMusic::get_instance().on_mci_notify(wparam, lparam, main_win_music::VOLUME_TABLE[arg_music_volume_table_index]);
        return 0;
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
        if (WindowKeyInput::get_instance().on_keydown(wparam, lparam)) {
            return 0;
        }
        break;
    case WM_CHAR:
        WindowKeyInput::get_instance().on_char(static_cast<WCHAR>(wparam));
        return 0;
    case WM_LBUTTONDOWN:
        return WindowSelection::on_button_down(td, lparam);
    case WM_LBUTTONUP:
        return WindowSelection::on_button_up(hwnd);
    case WM_MOUSEMOVE:
        return WindowSelection::on_mouse_move(hwnd, td, lparam);
    case WM_INITMENU:
        setup_menus();
        return 0;
    case WM_CLOSE:
        return on_close();
    case WM_QUERYENDSESSION:
        return on_end_session();
    case WM_QUIT:
        GameWindowShutdown::quit();
        return 0;
    case WM_COMMAND:
        process_menus(p_ptr, LOWORD(wparam));
        return 0;
    case WM_ACTIVATE:
        if (!wparam || HIWORD(lparam)) {
            break;
        }
        SubwindowVisibility::activate(hwnd);
        return 0;
    case WM_ACTIVATEAPP:
        if (IsIconic(td->w)) {
            break;
        }
        SubwindowVisibility::show_or_hide(wparam == 1);
        // アプリのアクティブ変化のあと、有効・無効の条件も見る
        [[fallthrough]];
    case WM_ENABLE:
        SubwindowVisibility::restore_when_disabled(wparam);
        break;
    }

    return DefWindowProc(hwnd, message, wparam, lparam);
}

/*!
 * @brief サブウィンドウのメッセージを、役割ごとの型へ振り分ける
 */
class SubWindowProcedure {
public:
    static LRESULT dispatch(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
};

/*!
 * @brief サブウィンドウのメッセージを処理する
 * @param hwnd メッセージを受け取ったウィンドウ
 * @param message ウィンドウメッセージ
 * @param wparam メッセージの WPARAM
 * @param lparam メッセージの LPARAM
 * @return 処理結果。振り分けないメッセージは既定の手続きへ渡す
 */
LRESULT SubWindowProcedure::dispatch(const HWND hwnd, const UINT message, const WPARAM wparam, const LPARAM lparam)
{
    auto *td = (term_data *)GetWindowLong(hwnd, 0);
    if (WindowResizeAction::apply(td, message, wparam, lparam)) {
        return 0;
    }

    switch (message) {
    case WM_NCCREATE:
        SetWindowLong(hwnd, 0, (LONG)my_td);
        break;
    case WM_CREATE:
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        WindowPaint::paint(hwnd, td, false);
        return 0;
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
        if (WindowKeyInput::get_instance().on_keydown(wparam, lparam)) {
            return 0;
        }
        break;
    case WM_CHAR:
        WindowKeyInput::get_instance().on_char(static_cast<WCHAR>(wparam));
        return 0;
    case WM_NCLBUTTONDOWN:
        if (SubwindowVisibility::hide_from_caption(td, wparam)) {
            return 0;
        }
        break;
    }

    return DefWindowProc(hwnd, message, wparam, lparam);
}

}

/*!
 * @brief メッセージを少なくとも 1 つ処理する
 * @param v 真のときは、メッセージが来るまで待つ
 * @return 待たない場合に保留が無ければ 1。処理したとき、または待ったあとは 0
 * @details main-gcu.cpp・main-x11.cpp・main-cap.cpp の TERM_XTRA_EVENT と同じ約束である。
 */
int term_xtra_win_event(int v)
{
    return WindowMessagePump::take(v);
}

/*!
 * @brief 保留中のメッセージをすべて処理する
 * @return 常に 0
 */
int term_xtra_win_flush()
{
    return WindowMessagePump::flush();
}

/*!
 * @brief メインウィンドウのウィンドウ手続き
 */
LRESULT PASCAL main_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return MainWindowProcedure::dispatch(hWnd, uMsg, wParam, lParam);
}

/*!
 * @brief サブウィンドウのウィンドウ手続き
 */
LRESULT PASCAL sub_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return SubWindowProcedure::dispatch(hWnd, uMsg, wParam, lParam);
}
