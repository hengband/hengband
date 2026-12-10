#pragma once
/*!
 * @file main-win-window-music.h
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウのアクティブ変化を BGM へ反映する
 */

#define NOMINMAX
#include <windows.h>

//! アクティブの変化に合わせて、BGM を止めるか再開する
class WindowMusicFocus {
public:
    static void apply(HWND hwnd, UINT message, WPARAM wparam);
};
