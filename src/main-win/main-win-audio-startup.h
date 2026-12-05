#pragma once
/*!
 * @file main-win-audio-startup.h
 * @brief 効果音と音楽の設定を反映する
 * @details windows.h はここには置かない。効果音の切り替えと音楽の初期化は .cpp に置く。
 */

//! 起動時の効果音と音楽。コマンドラインの指定を反映する
class AudioStartup {
public:
    static void apply();
};
