/*!
 * @file main-win-wndproc.cpp
 * @brief Windows版のウィンドウ手続き
 * @details キーや寸法やリサイズの判定は main-win-wndproc-decision に置く。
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
#include "main-win/main-win-wndproc-decision.h"
#include "save/save.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include "util/bit-flags-calculator.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <array>
#include <cstdint>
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

/*!
 * @brief Process at least one event
 * @details
 * 待たない場合、保留中のメッセージが無ければ非0を返す。
 * 呼び出し側がメッセージを取り切ったことを判定できるようにするためのもので、
 * main-gcu.cpp・main-x11.cpp・main-cap.cppのTERM_XTRA_EVENTと同じ約束である。
 */
int term_xtra_win_event(int v)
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
int term_xtra_win_flush()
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
static int term_keypress(int k)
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
    const auto control = any_bits(static_cast<ushort>(GetKeyState(VK_CONTROL)), 0x8000);
    const auto shift = any_bits(static_cast<ushort>(GetKeyState(VK_SHIFT)), 0x8000);
    const auto alt = any_bits(static_cast<ushort>(GetKeyState(VK_MENU)), 0x8000);
    SpecialKeyChord chord;
    chord.control = control;
    chord.shift = shift;
    chord.alt = alt;
    chord.special = special_key[(byte)(wParam)] || (alt && !ignore_key[(byte)(wParam)]);
    chord.virtual_key = static_cast<int>(wParam);
    chord.extended = any_bits(static_cast<ulong>(lParam), 0x1000000UL);
    chord.scan_code = LOBYTE(HIWORD(lParam));
    const auto keys = chord.keys();
    term_no_press = keys.drop_next_character;
    if (!keys.consumed) {
        return false;
    }

    for (const auto code : keys.codes) {
        term_keypress(code);
    }
    return true;
}

/*!
 * @brief ウィンドウのアクティブ/非アクティブのハンドラ
 */
static void handle_app_active(HWND hWnd, UINT uMsg, WPARAM wParam, [[maybe_unused]] LPARAM lParam)
{
    auto iconic = false;
    if (uMsg == WM_WINDOWPOSCHANGING) {
        iconic = IsIconic(hWnd) != FALSE;
    }
    const MusicFocusChange change{ use_pause_music_inactive, static_cast<int>(uMsg), wParam != 0, iconic };
    switch (change.effect()) {
    case MusicFocus::Resume:
        main_win_music::resume_music();
        break;
    case MusicFocus::Pause:
        main_win_music::pause_music();
        break;
    case MusicFocus::Keep:
        break;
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
    const TermClientGrid grid{ width, height, static_cast<int>(td->size_ow1), static_cast<int>(td->size_ow2), static_cast<int>(td->size_oh1), static_cast<int>(td->size_oh2), td->tile_wid, td->tile_hgt };

    TERM_LEN cols = grid.columns();
    TERM_LEN rows = grid.rows();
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
    unsigned position_flags = 0;
    if (td && td->w && !td->size_hack && uMsg == WM_WINDOWPOSCHANGED) {
        position_flags = reinterpret_cast<WINDOWPOS *>(lParam)->flags;
    }
    WindowResize resize;
    resize.has_terminal = td != nullptr;
    resize.has_window = td && td->w;
    resize.size_hack = td && td->size_hack;
    resize.message = static_cast<int>(uMsg);
    resize.size_kind = static_cast<int>(wParam);
    resize.position_flags = position_flags;
    switch (resize.step()) {
    case WindowResizeStep::ApplyMinimum: {
        const TermMinimumClient minimum{ is_main_term(td), td->tile_wid, td->tile_hgt, static_cast<int>(td->size_ow1), static_cast<int>(td->size_ow2), static_cast<int>(td->size_oh1), static_cast<int>(td->size_oh2) };
        RECT rc{ 0, 0, minimum.width(), minimum.height() };
        AdjustWindowRectEx(&rc, td->dwStyle, TRUE, td->dwExStyle);

        MINMAXINFO *lpmmi = (MINMAXINFO *)lParam;
        lpmmi->ptMinTrackSize.x = rc.right - rc.left;
        lpmmi->ptMinTrackSize.y = rc.bottom - rc.top;

        return true;
    }
    case WindowResizeStep::RefitAndResizeWindow:
        fit_term_size_to_window(td, true);
        return true;
    case WindowResizeStep::Refit:
        fit_term_size_to_window(td);
        return true;
    case WindowResizeStep::HideSubwindows:
        for (int i = 1; i < MAX_TERM_DATA; i++) {
            if (data[i].visible) {
                ShowWindow(data[i].w, SW_HIDE);
            }
        }
        return true;
    case WindowResizeStep::RefitAndShowSubwindows:
        fit_term_size_to_window(td);

        td->size_hack = true;
        for (int i = 1; i < MAX_TERM_DATA; i++) {
            if (data[i].visible) {
                ShowWindow(data[i].w, SW_SHOWNA);
            }
        }
        td->size_hack = false;
        return true;
    case WindowResizeStep::Ignore:
        return false;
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
    // 覚えていた上位サロゲートは、この文字が対になる下位サロゲートでなければ捨てる
    static Utf16KeyDecoder decoder;
    const auto unit = decoder.take(static_cast<char16_t>(wc), term_no_press);
    if (term_no_press) {
        term_no_press = false;
    }
    if (unit.action != Utf16KeyUnit::Action::Encode) {
        return;
    }
    if (unit.pair) {
        const WCHAR pair[] = { static_cast<WCHAR>(unit.first), static_cast<WCHAR>(unit.second), L'\0' };
        term_keypress(to_multibyte(pair).c_str());
        return;
    }

    const WCHAR str[] = { static_cast<WCHAR>(unit.first), L'\0' };
    term_keypress(to_multibyte(str).c_str());
}

/*!
 * @brief メインウィンドウのウィンドウ手続き
 */
LRESULT PASCAL main_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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
        mousex = CellHit{ LOWORD(lParam), td->tile_wid, td->cols }.cell();
        mousey = CellHit{ HIWORD(lParam), td->tile_hgt, td->rows }.cell();
        mouse_down = true;
        oldx = mousex;
        oldy = mousey;
        return 0;
    }
    case WM_LBUTTONUP: {
        if (!mouse_down) {
            return 0;
        }
        const auto selected = CellSpan{ oldx, oldy, mousex, mousey }.range();
        const TERM_LEN dx = selected.columns;
        const TERM_LEN dy = selected.rows;
        const TERM_LEN ox = selected.origin_column;
        const TERM_LEN oy = selected.origin_row;

        mouse_down = false;
        paint_rect = false;

        ClipboardRows clipboard;
        for (auto i = 0; i < dy; i++) {
            // 選択範囲の端で分断された全角文字は空白になる
            std::string row;
            data[0].t.scr->append_text(ox, oy + i, dx, row);
            clipboard.rows.push_back(std::move(row));
        }
        const auto text = clipboard.text();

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

        const auto cx = CellHit{ LOWORD(lParam), td->tile_wid, td->cols }.cell();
        const auto cy = CellHit{ HIWORD(lParam), td->tile_hgt, td->rows }.cell();

        if (paint_rect) {
            const auto previous = CellSpan{ oldx, oldy, mousex, mousey }.range();
            term_inversed_area(hWnd, previous.origin_column, previous.origin_row, previous.columns, previous.rows);
        } else {
            paint_rect = true;
        }

        const auto next = CellSpan{ cx, cy, mousex, mousey }.range();
        term_inversed_area(hWnd, next.origin_column, next.origin_row, next.columns, next.rows);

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
 * @brief サブウィンドウのウィンドウ手続き
 */
LRESULT PASCAL sub_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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
