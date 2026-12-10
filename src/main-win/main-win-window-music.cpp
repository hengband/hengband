/*!
 * @file main-win-window-music.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウのアクティブ変化を BGM へ反映する
 */

#include "main-win/main-win-window-music.h"
#include "game-option/runtime-arguments.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-wndproc-decision.h"

/*!
 * @brief アクティブの変化を、BGM の停止と再開へ反映する
 * @param hwnd 変化したウィンドウ
 * @param message ウィンドウメッセージ
 * @param wparam アクティブになったかどうか
 */
void WindowMusicFocus::apply(const HWND hwnd, const UINT message, const WPARAM wparam)
{
    auto iconic = false;
    if (message == WM_WINDOWPOSCHANGING) {
        iconic = IsIconic(hwnd) != FALSE;
    }

    const MusicFocusChange change{ use_pause_music_inactive, static_cast<int>(message), wparam != 0, iconic };
    switch (change.effect()) {
    case MusicFocus::Resume:
        main_win_music::resume_music();
        return;
    case MusicFocus::Pause:
        main_win_music::pause_music();
        return;
    case MusicFocus::Keep:
        return;
    }
}
