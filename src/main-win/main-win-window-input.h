#pragma once
/*!
 * @file main-win-window-input.h
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウのキー入力と、マウス選択のコピー
 */

#include "main-win/main-win-term.h"
#include "main-win/main-win-wndproc-decision.h"

//! メインとサブの両方で共有するキー入力
class WindowKeyInput {
public:
    static WindowKeyInput &get_instance();

    bool on_keydown(WPARAM wparam, LPARAM lparam);
    void on_char(WCHAR unit);

    WindowKeyInput(const WindowKeyInput &) = delete;
    WindowKeyInput(WindowKeyInput &&) = delete;
    WindowKeyInput &operator=(const WindowKeyInput &) = delete;
    WindowKeyInput &operator=(WindowKeyInput &&) = delete;

private:
    WindowKeyInput() = default;

    static WindowKeyInput instance;

    bool drop_next_character = false;
    Utf16KeyDecoder decoder{};
};

//! メインウィンドウで選択した文字を、クリップボードへ渡す
class WindowClipboard {
public:
    static void copy_selection(HWND hwnd, const CellRange &selected);
};

//! メインウィンドウのマウス選択を、クリップボードのコピーまで行う
class WindowSelection {
public:
    static LRESULT on_button_down(term_data *td, LPARAM lparam);
    static LRESULT on_mouse_move(HWND hwnd, term_data *td, LPARAM lparam);
    static LRESULT on_button_up(HWND hwnd);

private:
    static CellSelection selection;
};
