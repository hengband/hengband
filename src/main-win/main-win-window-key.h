#pragma once
/*!
 * @file main-win-window-key.h
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウのキー入力をゲームのキーキューへ積む
 */

#include "main-win/main-win-wndproc-decision.h"

#define NOMINMAX
#include <windows.h>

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
