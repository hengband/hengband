/*!
 * @file main-win-wndproc.cpp
 * @brief Windows版のウィンドウ手続き
 */

#include "main-win/main-win-wndproc.h"
#include "core/player-processor.h"
#include "core/special-internal-keys.h"
#include "core/stuff-handler.h"
#include "game-option/runtime-arguments.h"
#include "io/input-key-acceptor.h"
#include "io/signal-handlers.h"
#include "io/write-diary.h"
#include "locale/language-switcher.h"
#include "main-win/main-win-mci.h"
#include "main-win/main-win-menu.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-utils.h"
#include "save/save.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include "util/bit-flags-calculator.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

static bool is_main_term(term_data *td)
{
    return td == &data[0];
}
term_data *my_td; //!< Hack -- global "window creation" pointer

/*
 * Flag for macro trigger with dump ASCII
 */
static bool term_no_press = false;

/*
 * Copy and paste
 */
static bool mouse_down = false;
static bool paint_rect = false;
static TERM_LEN mousex = 0, mousey = 0;
static TERM_LEN oldx, oldy;

/*
 * Hack -- define which keys are "special"
 */
bool special_key[256];
bool ignore_key[256];

/*!
 * @brief Process at least one event
 * @details
 * 待たない場合、保留中のメッセージが無ければ非0を返す。
 * 呼び出し側がメッセージを取り切ったことを判定できるようにするためのもので、
 * main-gcu.cpp・main-x11.cpp・main-cap.cppのTERM_XTRA_EVENTと同じ約束である。
 */
errr term_xtra_win_event(int v)
{
    MSG msg;
    if (v) {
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
 * @brief Process all pending events
 */
errr term_xtra_win_flush()
{
    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}

/*!
 * @brief Add a keypress to the "queue"
 */
static errr term_keypress(int k)
{
    /* Refuse to enqueue non-keys */
    if (!k) {
        return -1;
    }

    /* Store the char, advance the queue */
    game_term->key_queue[game_term->key_head++] = (char)k;

    /* Circular queue, handle wrap */
    if (game_term->key_head == game_term->key_size) {
        game_term->key_head = 0;
    }

    if (game_term->key_head != game_term->key_tail) {
        return 0;
    }

    return 1;
}

/*!
 * @brief Add a keypress to the "queue"
 * @details マルチバイト文字をkey_queueに追加する。
 * @param str マルチバイト文字列
 */
static void term_keypress(char *str)
{
    if (str) {
        char *psrc = str;
        while (*psrc) {
            term_keypress(*psrc);
            ++psrc;
        }
    }
}

/*!
 * @brief キーダウンのハンドラ
 */
static bool process_keydown(WPARAM wParam, LPARAM lParam)
{
    auto mc = any_bits(static_cast<ushort>(GetKeyState(VK_CONTROL)), 0x8000);
    auto ms = any_bits(static_cast<ushort>(GetKeyState(VK_SHIFT)), 0x8000);
    auto ma = any_bits(static_cast<ushort>(GetKeyState(VK_MENU)), 0x8000);
    term_no_press = ma;
    if (special_key[(byte)(wParam)] || (ma && !ignore_key[(byte)(wParam)])) {
        bool ext_key = any_bits(static_cast<ulong>(lParam), 0x1000000UL);
        bool numpad = false;

        term_keypress(31);
        if (mc) {
            term_keypress('C');
        }
        if (ms) {
            term_keypress('S');
        }
        if (ma) {
            term_keypress('A');
        }

        const auto i = LOBYTE(HIWORD(lParam));
        term_keypress('x');
        switch (wParam) {
        case VK_DIVIDE:
            term_no_press = true;
            [[fallthrough]];
        case VK_RETURN:
            numpad = ext_key;
            break;
        case VK_NUMPAD0:
        case VK_NUMPAD1:
        case VK_NUMPAD2:
        case VK_NUMPAD3:
        case VK_NUMPAD4:
        case VK_NUMPAD5:
        case VK_NUMPAD6:
        case VK_NUMPAD7:
        case VK_NUMPAD8:
        case VK_NUMPAD9:
        case VK_ADD:
        case VK_MULTIPLY:
        case VK_SUBTRACT:
        case VK_SEPARATOR:
        case VK_DECIMAL:
            term_no_press = true;
            [[fallthrough]];
        case VK_CLEAR:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_INSERT:
        case VK_DELETE:
        case VK_UP:
        case VK_DOWN:
        case VK_LEFT:
        case VK_RIGHT:
            numpad = !ext_key;
        }

        if (numpad) {
            term_keypress('K');
        }

        term_keypress(hexify_upper(i));
        term_keypress(hexify_lower(i));
        term_keypress(13);

        return 1;
    }

    return 0;
}

/*!
 * @brief ウィンドウのアクティブ/非アクティブのハンドラ
 */
static void handle_app_active(HWND hWnd, UINT uMsg, WPARAM wParam, [[maybe_unused]] LPARAM lParam)
{
    switch (uMsg) {
    case WM_ACTIVATEAPP: {
        if (wParam) {
            if (use_pause_music_inactive) {
                main_win_music::resume_music();
            }
        } else {
            if (use_pause_music_inactive) {
                main_win_music::pause_music();
            }
        }
        break;
    }
    case WM_WINDOWPOSCHANGING: {
        if (!IsIconic(hWnd)) {
            if (use_pause_music_inactive) {
                main_win_music::resume_music();
            }
        }
        break;
    }
    }
}

/*!
 * @brief ターミナルのサイズをウインドウのサイズに合わせる
 * @param td term_dataのポインタ
 * @param recalc_window_size trueの場合に行列数からウインドウサイズを再計算し設定する
 */
static void fit_term_size_to_window(term_data *td, bool recalc_window_size = false)
{
    RECT rc;
    ::GetClientRect(td->w, &rc);
    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;

    TERM_LEN cols = (width - td->size_ow1 - td->size_ow2) / td->tile_wid;
    TERM_LEN rows = (height - td->size_oh1 - td->size_oh2) / td->tile_hgt;
    if ((td->cols != cols) || (td->rows != rows)) {
        td->cols = cols;
        td->rows = rows;
        if (is_main_term(td) && !IsZoomed(td->w) && !IsIconic(td->w)) {
            normsize.x = td->cols;
            normsize.y = td->rows;
        }

        rebuild_term(td, recalc_window_size);

        if (!is_main_term(td) && AngbandWorld::get_instance().character_dungeon) {
            DeferredUpdateRequests::get_instance().fill_up_sub_flags();
            handle_stuff(p_ptr);
        }
    }
}

/*!
 * @brief Windowのリサイズをハンドリング
 * @retval true ウインドウメッセージを処理した
 * @retval false ウインドウメッセージを処理していない
 */
static bool handle_window_resize(term_data *td, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!td) {
        return false;
    }
    if (!td->w) {
        return false;
    }

    switch (uMsg) {
    case WM_GETMINMAXINFO: {
        const bool is_main = is_main_term(td);
        const int min_cols = (is_main) ? MAIN_TERM_MIN_COLS : 20;
        const int min_rows = (is_main) ? MAIN_TERM_MIN_ROWS : 3;
        const LONG w = min_cols * td->tile_wid + td->size_ow1 + td->size_ow2;
        const LONG h = min_rows * td->tile_hgt + td->size_oh1 + td->size_oh2 + 1;
        RECT rc{ 0, 0, w, h };
        AdjustWindowRectEx(&rc, td->dwStyle, TRUE, td->dwExStyle);

        MINMAXINFO *lpmmi = (MINMAXINFO *)lParam;
        lpmmi->ptMinTrackSize.x = rc.right - rc.left;
        lpmmi->ptMinTrackSize.y = rc.bottom - rc.top;

        return true;
    }
    case WM_EXITSIZEMOVE: {
        fit_term_size_to_window(td, true);
        return true;
    }
    case WM_WINDOWPOSCHANGED: {
        if (!td->size_hack) {
            WINDOWPOS *pos = (WINDOWPOS *)lParam;
            if ((pos->flags & (SWP_NOCOPYBITS | SWP_NOSIZE)) == 0) {
                fit_term_size_to_window(td);
                return true;
            }
        }
        break;
    }
    case WM_SIZE: {
        if (td->size_hack) {
            break;
        }

        //!< @todo 二重のswitch文。後で分割する.
        switch (wParam) {
        case SIZE_MINIMIZED: {
            for (int i = 1; i < MAX_TERM_DATA; i++) {
                if (data[i].visible) {
                    ShowWindow(data[i].w, SW_HIDE);
                }
            }

            return true;
        }
        case SIZE_MAXIMIZED:
        case SIZE_RESTORED: {
            fit_term_size_to_window(td);

            td->size_hack = true;
            for (int i = 1; i < MAX_TERM_DATA; i++) {
                if (data[i].visible) {
                    ShowWindow(data[i].w, SW_SHOWNA);
                }
            }

            td->size_hack = false;

            return true;
        }
        }

        break;
    }
    }

    return false;
}

/*!
 * @brief WM_CHAR で受け取った文字を、内部の文字コードにしてキー入力に積む
 * @param wc 受け取った文字 (UTF-16 の 1 単位)
 * @details 日本語版 (内部の文字コードは UTF-8) では、サロゲートペアの文字 (絵文字など) が上位と下位の 2 回の WM_CHAR に分かれて届く。
 * 上位サロゲートを覚えておき、続く下位サロゲートと合わせて変換する (片方だけでは UTF-8 にできない)。
 * 英語版では、サロゲートペアの文字はどのみち変換できないので、これまでどおり 1 単位ずつ変換する。
 * キーダウンで処理したキーの WM_CHAR (term_no_press) は捨てる。
 */
static void keypress_wm_char(WCHAR wc)
{
#ifdef JP
    // 覚えていた上位サロゲートは、この文字が対になる下位サロゲートでなければ捨てる
    static WCHAR high_surrogate = L'\0';
    const auto prev_high_surrogate = std::exchange(high_surrogate, L'\0');
#endif
    if (term_no_press) {
        term_no_press = false;
        return;
    }

#ifdef JP
    if (IS_HIGH_SURROGATE(wc)) {
        high_surrogate = wc;
        return;
    }

    if (IS_LOW_SURROGATE(wc)) {
        // 対になる上位サロゲートの無い下位サロゲートは UTF-8 にできない (U+FFFD になる) ので捨てる
        if (prev_high_surrogate != L'\0') {
            const WCHAR pair[] = { prev_high_surrogate, wc, L'\0' };
            term_keypress(to_multibyte(pair).c_str());
        }

        return;
    }
#endif
    const WCHAR str[] = { wc, L'\0' };
    term_keypress(to_multibyte(str).c_str());
}

/*!
 * @brief メインウインドウ用ウインドウプロシージャ
 */
LRESULT PASCAL angband_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    term_data *td = (term_data *)GetWindowLong(hWnd, 0);

    handle_app_active(hWnd, uMsg, wParam, lParam);
    if (handle_window_resize(td, uMsg, wParam, lParam)) {
        return 0;
    }

    switch (uMsg) {
    case WM_NCCREATE: {
        SetWindowLong(hWnd, 0, (LONG)(my_td));
        break;
    }
    case WM_CREATE: {
        setup_mci(hWnd);
        return 0;
    }
    case WM_ERASEBKGND: {
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        if (td) {
            if (!td->render(ps.rcPaint)) {
                SetBkColor(hdc, RGB(0, 0, 0));
                ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &ps.rcPaint, NULL, 0, NULL);
            }
        }
        EndPaint(hWnd, &ps);
        ValidateRect(hWnd, NULL);
        return 0;
    }
    case MM_MCINOTIFY: {
        main_win_music::on_mci_notify(wParam, lParam, main_win_music::VOLUME_TABLE[arg_music_volume_table_index]);

        return 0;
    }
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN: {
        if (process_keydown(wParam, lParam)) {
            return 0;
        }
        break;
    }
    case WM_CHAR: {
        // wParam is WCHAR because using RegisterClassW
        keypress_wm_char(static_cast<WCHAR>(wParam));
        return 0;
    }
    case WM_LBUTTONDOWN: {
        if (macro_running()) {
            return 0;
        }
        mousex = std::min<int>(LOWORD(lParam) / td->tile_wid, td->cols - 1);
        mousey = std::min<int>(HIWORD(lParam) / td->tile_hgt, td->rows - 1);
        mouse_down = true;
        oldx = mousex;
        oldy = mousey;
        return 0;
    }
    case WM_LBUTTONUP: {
        if (!mouse_down) {
            return 0;
        }
        TERM_LEN dx = abs(oldx - mousex) + 1;
        TERM_LEN dy = abs(oldy - mousey) + 1;
        TERM_LEN ox = (oldx > mousex) ? mousex : oldx;
        TERM_LEN oy = (oldy > mousey) ? mousey : oldy;

        mouse_down = false;
        paint_rect = false;

        std::string text;
        for (auto i = 0; i < dy; i++) {
            // 選択範囲の端で分断された全角文字は空白になる
            std::string s;
            data[0].t.scr->append_text(ox, oy + i, dx, s);

#ifdef JP
            // NUL の後ろは NUL で埋める
            if (const auto nul_pos = s.find('\0'); nul_pos != std::string::npos) {
                std::fill(s.begin() + nul_pos, s.end(), '\0');
            }
#endif
            for (const auto c : s) {
                text.push_back(_((c == 127) ? '#' : c, c));
            }
            if (dy > 1) {
                text.append("\r\n");
            }
        }

#ifdef JP
        // CF_TEXT はシステムのロケールのコードページ (日本語の Windows では CP932) で読まれるので、UTF-16 にして CF_UNICODETEXT で渡す
        constexpr auto clipboard_format = CF_UNICODETEXT;
        to_wchar wide_text(text);
        if (wide_text.wc_str() == nullptr) {
            // 変換できなければ、クリップボードの今の中身を消さずに残す
            return 0;
        }

        const std::wstring_view clipboard_text(wide_text.wc_str());
#else
        constexpr auto clipboard_format = CF_TEXT;
        const std::string_view clipboard_text(text);
#endif
        const auto clipboard_size = (clipboard_text.length() + 1) * sizeof(clipboard_text[0]);
        const auto window_size = GlobalAlloc(GHND, clipboard_size);
        if (window_size == NULL) {
            return 0;
        }

        // 終端の NUL も写す。写せなければ、クリップボードの今の中身を消さずに残す
        auto *global_lock = GlobalLock(window_size);
        if (global_lock == NULL) {
            GlobalFree(window_size);
            return 0;
        }

        std::memcpy(global_lock, clipboard_text.data(), clipboard_size);
        GlobalUnlock(window_size);

        if (!OpenClipboard(hWnd)) {
            GlobalFree(window_size);
            return 0;
        }

        EmptyClipboard();
        if (SetClipboardData(clipboard_format, window_size) == NULL) {
            CloseClipboard();
            GlobalFree(window_size);
            return 0;
        }

        CloseClipboard();
        term_redraw();
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!mouse_down) {
            return 0;
        }

        int dx, dy;
        auto cx = std::min<int>(LOWORD(lParam) / td->tile_wid, td->cols - 1);
        auto cy = std::min<int>(HIWORD(lParam) / td->tile_hgt, td->rows - 1);
        int ox, oy;

        if (paint_rect) {
            dx = abs(oldx - mousex) + 1;
            dy = abs(oldy - mousey) + 1;
            ox = (oldx > mousex) ? mousex : oldx;
            oy = (oldy > mousey) ? mousey : oldy;
            term_inversed_area(hWnd, ox, oy, dx, dy);
        } else {
            paint_rect = true;
        }

        dx = abs(cx - mousex) + 1;
        dy = abs(cy - mousey) + 1;
        ox = (cx > mousex) ? mousex : cx;
        oy = (cy > mousey) ? mousey : cy;
        term_inversed_area(hWnd, ox, oy, dx, dy);

        oldx = cx;
        oldy = cy;
        return 0;
    }
    case WM_INITMENU: {
        setup_menus();
        return 0;
    }
    case WM_CLOSE: {
        if (!game_in_progress || !AngbandWorld::get_instance().character_generated) {
            quit("");
            return 0;
        }

        if (!can_save) {
            plog(_("今は終了できません。", "You may not do that right now."));
            return 0;
        }

        msg_flag = false;
        auto &floor = *p_ptr->current_floor_ptr;
        floor.forget_lite();
        floor.forget_view();
        floor.forget_mon_lite();
        term_key_push(SPECIAL_KEY_QUIT);
        return 0;
    }
    case WM_QUERYENDSESSION: {
        if (!game_in_progress || !AngbandWorld::get_instance().character_generated) {
            quit("");
            return 0;
        }

        msg_flag = false;
        if (p_ptr->chp < 0) {
            p_ptr->is_dead = false;
        }
        exe_write_diary(*p_ptr->current_floor_ptr, DiaryKind::GAMESTART, 0, _("----ゲーム中断----", "---- Save and Exit Game ----"));
        AngbandSystem::get_instance().set_panic_save(true);
        signals_ignore_tstp();
        p_ptr->died_from = _("(緊急セーブ)", "(panic save)");
        (void)save_player(p_ptr);
        quit("");
        return 0;
    }
    case WM_QUIT: {
        quit("");
        return 0;
    }
    case WM_COMMAND: {
        process_menus(p_ptr, LOWORD(wParam));
        return 0;
    }
    case WM_ACTIVATE: {
        if (!wParam || HIWORD(lParam)) {
            break;
        }

        for (int i = 1; i < MAX_TERM_DATA; i++) {
            if (!data[i].posfix) {
                term_window_pos(&data[i], hWnd);
            }
        }

        SetFocus(hWnd);
        return 0;
    }
    case WM_ACTIVATEAPP: {
        if (IsIconic(td->w)) {
            break;
        }

        for (int i = 1; i < MAX_TERM_DATA; i++) {
            if (data[i].visible) {
                if (wParam == 1) {
                    ShowWindow(data[i].w, SW_SHOWNA);
                } else {
                    ShowWindow(data[i].w, SW_HIDE);
                }
            }
        }
    }
        [[fallthrough]];
    case WM_ENABLE: {
        if (wParam == FALSE && keep_subwindows) {
            for (int i = 1; i < MAX_TERM_DATA; i++) {
                if (data[i].visible) {
                    ShowWindow(data[i].w, SW_SHOWNA);
                }
            }
        }
    }
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

/*!
 * @brief サブウインドウ用ウインドウプロシージャ
 */
LRESULT PASCAL AngbandListProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    term_data *td = (term_data *)GetWindowLong(hWnd, 0);
    if (handle_window_resize(td, uMsg, wParam, lParam)) {
        return 0;
    }

    switch (uMsg) {
    case WM_NCCREATE: {
        SetWindowLong(hWnd, 0, (LONG)(my_td));
        break;
    }
    case WM_CREATE: {
        return 0;
    }
    case WM_ERASEBKGND: {
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        if (td) {
            if (!td->render(ps.rcPaint)) {
                SetBkColor(hdc, RGB(0, 0, 0));
                ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &ps.rcPaint, NULL, 0, NULL);
            }
        }
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN: {
        if (process_keydown(wParam, lParam)) {
            return 0;
        }

        break;
    }
    case WM_CHAR: {
        // wParam is WCHAR because using RegisterClassW
        keypress_wm_char(static_cast<WCHAR>(wParam));
        return 0;
    }
    case WM_NCLBUTTONDOWN: {
        if (wParam == HTCLOSE) {
            wParam = HTSYSMENU;
        }

        if (wParam == HTSYSMENU) {
            if (td->visible) {
                td->visible = false;
                ShowWindow(td->w, SW_HIDE);
            }

            return 0;
        }

        break;
    }
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}
