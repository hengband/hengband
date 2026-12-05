#pragma once
/*!
 * @file main-win-startup-hooks.h
 * @brief ウィンドウの前後で警告と終了処理を切り替える
 * @details windows.h はここには置かない。ダイアログとアイコンの破棄は .cpp に置く。
 */

//! ウィンドウが無い間と、ウィンドウができた後の plog と quit
class StartupHooks {
public:
    static void install_before_windows();
    static void install_after_windows();
};
