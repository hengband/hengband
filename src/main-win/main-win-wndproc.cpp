/*!
 * @file main-win-wndproc.cpp
 * @date 2026/12/10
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
#include "main-win/main-win-mci.h"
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
#include <array>
#include <cstdint>

term_data *my_td; //!< Hack -- global "window creation" pointer

//! 特殊キーにする仮想キー
const std::array<uint8_t, 77> special_key_list = {
    VK_CLEAR,
    VK_PAUSE,
    VK_CAPITAL,
    VK_KANA,
    VK_JUNJA,
    VK_FINAL,
    VK_KANJI,
    VK_CONVERT,
    VK_NONCONVERT,
    VK_ACCEPT,
    VK_MODECHANGE,
    VK_PRIOR,
    VK_NEXT,
    VK_END,
    VK_HOME,
    VK_LEFT,
    VK_UP,
    VK_RIGHT,
    VK_DOWN,
    VK_SELECT,
    VK_PRINT,
    VK_EXECUTE,
    VK_SNAPSHOT,
    VK_INSERT,
    VK_DELETE,
    VK_HELP,
    VK_APPS,
    VK_NUMPAD0,
    VK_NUMPAD1,
    VK_NUMPAD2,
    VK_NUMPAD3,
    VK_NUMPAD4,
    VK_NUMPAD5,
    VK_NUMPAD6,
    VK_NUMPAD7,
    VK_NUMPAD8,
    VK_NUMPAD9,
    VK_MULTIPLY,
    VK_ADD,
    VK_SEPARATOR,
    VK_SUBTRACT,
    VK_DECIMAL,
    VK_DIVIDE,
    VK_F1,
    VK_F2,
    VK_F3,
    VK_F4,
    VK_F5,
    VK_F6,
    VK_F7,
    VK_F8,
    VK_F9,
    VK_F10,
    VK_F11,
    VK_F12,
    VK_F13,
    VK_F14,
    VK_F15,
    VK_F16,
    VK_F17,
    VK_F18,
    VK_F19,
    VK_F20,
    VK_F21,
    VK_F22,
    VK_F23,
    VK_F24,
    VK_NUMLOCK,
    VK_SCROLL,
    VK_ATTN,
    VK_CRSEL,
    VK_EXSEL,
    VK_EREOF,
    VK_PLAY,
    VK_ZOOM,
    VK_NONAME,
    VK_PA1,
};

//! 修飾キーがあってもマクロにしないキー。メニュー文字を含む
const std::array<uint8_t, 17> ignore_key_list = {
    VK_ESCAPE,
    VK_TAB,
    VK_SPACE,
    'F',
    'W',
    'O',
    /*'H',*/ /* these are menu characters.*/
    VK_SHIFT,
    VK_CONTROL,
    VK_MENU,
    VK_LWIN,
    VK_RWIN,
    VK_LSHIFT,
    VK_RSHIFT,
    VK_LCONTROL,
    VK_RCONTROL,
    VK_LMENU,
    VK_RMENU,
};

bool special_key[256];
bool ignore_key[256];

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
    const GameWindowClose choice(game_in_progress, AngbandWorld::get_instance().character_generated);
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
    const GameWindowClose choice(game_in_progress, AngbandWorld::get_instance().character_generated);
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
        setup_mci(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        WindowPaint::paint(hwnd, td, true);
        return 0;
    case MM_MCINOTIFY:
        main_win_music::on_mci_notify(wparam, lparam, main_win_music::VOLUME_TABLE[arg_music_volume_table_index]);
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
