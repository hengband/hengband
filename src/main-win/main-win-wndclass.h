#pragma once
/*!
 * @file main-win-wndclass.h
 * @brief メインウィンドウとサブウィンドウのウィンドウクラス
 */

#include <string_view>
#define NOMINMAX
#include <windows.h>

//! サブウィンドウのウィンドウクラス名。Windows API へは .data() で渡す
constexpr std::wstring_view ANGBAND_WINDOW_CLASS = L"AngList";

//! アプリケーションのアイコン。登録時に読み、終了時に破棄する
extern HICON hIcon;

void register_wndclass();
