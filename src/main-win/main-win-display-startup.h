#pragma once
/*!
 * @file main-win-display-startup.h
 * @brief 資料、色、ウィンドウ、タイル、壁紙を用意する
 * @details windows.h はここには置かない。各段階の適用は .cpp に置く。
 */

//! 画面の起動。順は DisplayStartupOrder が持つ
class DisplayStartup {
public:
    static void initialize();
};
