#pragma once
/*!
 * @file main-win-display-startup-plan.h
 * @brief 画面を用意する順
 * @details windows.h はここには置かない。資料の読み込み、色、ウィンドウ、タイル、壁紙の適用は呼び出し側が行う。
 */

#include <array>

//! 画面を用意する一段階
enum class DisplayStartupStep {
    Library,
    Colors,
    Windows,
    Graphics,
    Background,
};

//! 資料、色、ウィンドウ、タイル、壁紙の順
class DisplayStartupOrder {
public:
    /*!
     * @brief 画面を用意する順を返す
     * @return 資料、色、ウィンドウ、タイル、壁紙
     * @details ヘッダで定義する。std::array を別の翻訳単位から返すと C4686 になる
     */
    static constexpr std::array<DisplayStartupStep, 5> steps()
    {
        return {
            DisplayStartupStep::Library,
            DisplayStartupStep::Colors,
            DisplayStartupStep::Windows,
            DisplayStartupStep::Graphics,
            DisplayStartupStep::Background,
        };
    }
};
