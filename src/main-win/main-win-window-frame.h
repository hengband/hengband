#pragma once
/*!
 * @file main-win-window-frame.h
 * @date 2026/12/12
 * @author Hourier
 * @brief ウィンドウの寸法、描画、BGM、サブウィンドウの表示
 * @details 寸法と BGM の判定は wndproc-decision が行う。ここは Win32 の反映を行う。
 */

#include "main-win/main-win-term.h"

/*!
 * @brief メインウィンドウの通常サイズと最大化
 * @details プロセスに 1 つ。最大化する前の列数と行数、前回の最大化を覚える。
 */
class AngbandWindowFrame {
public:
    AngbandWindowFrame(const AngbandWindowFrame &) = delete;
    AngbandWindowFrame(AngbandWindowFrame &&) = delete;
    AngbandWindowFrame &operator=(const AngbandWindowFrame &) = delete;
    AngbandWindowFrame &operator=(AngbandWindowFrame &&) = delete;

    static AngbandWindowFrame &get_instance();

    const POINT &normal_size() const;
    void remember_normal_size(LONG columns, LONG rows);
    bool was_maximized() const;
    void remember_maximized(bool zoomed);

private:
    AngbandWindowFrame() = default;

    static AngbandWindowFrame instance;

    POINT normal_grid{}; //!< 最大化する前のメインウィンドウの列数と行数
    bool maximized = false; //!< 前回、メインウィンドウが最大化されていた
};

//! リサイズメッセージを、ターミナルの寸法とサブウィンドウの表示へ反映する
class WindowResizeAction {
public:
    static bool apply(term_data *td, UINT message, WPARAM wparam, LPARAM lparam);
};

//! ウィンドウの再描画で、ターミナルを描く
class WindowPaint {
public:
    static void paint(HWND hwnd, term_data *td, bool validate_after);
};

//! アクティブの変化に合わせて、BGM を止めるか再開する
class WindowMusicFocus {
public:
    static void apply(HWND hwnd, UINT message, WPARAM wparam);
};

/*!
 * @brief サブウィンドウの表示と、フォーカスが無くても残すか
 * @details プロセスに 1 つ。残すかの初期値はオン。ini のキーが無いときは、読み込み側がオフにする。
 */
class SubwindowVisibility {
public:
    SubwindowVisibility(const SubwindowVisibility &) = delete;
    SubwindowVisibility(SubwindowVisibility &&) = delete;
    SubwindowVisibility &operator=(const SubwindowVisibility &) = delete;
    SubwindowVisibility &operator=(SubwindowVisibility &&) = delete;

    static SubwindowVisibility &get_instance();

    bool keeps_subwindows() const;
    void remember_subwindows(bool keep);
    void toggle_subwindows();

    static void activate(HWND owner);
    static void show_or_hide(bool active);
    static void restore_when_disabled(WPARAM enabled_state);
    static bool hide_from_caption(term_data *td, WPARAM hit);

private:
    SubwindowVisibility() = default;

    static SubwindowVisibility instance;

    bool keep_subwindows = true; //!< フォーカスが無くてもサブウィンドウを表示する
};
