/*!
 * @file main-win-display-startup.cpp
 * @brief 資料、色、ウィンドウ、タイル、壁紙を用意する
 */

#include "main-win/main-win-display-startup.h"
#include "game-option/runtime-arguments.h"
#include "main-win/graphics-mode.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-display-startup-plan.h"
#include "main-win/main-win-init-stuff.h"
#include "main-win/main-win-init-windows.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-hook.h"

/*!
 * @brief 資料を読み、色とウィンドウとタイルと壁紙を用意する
 * @details 順は DisplayStartupOrder が持つ。
 */
void DisplayStartup::initialize()
{
    for (const auto step : DisplayStartupOrder::steps()) {
        switch (step) {
        case DisplayStartupStep::Library:
            init_stuff();
            break;
        case DisplayStartupStep::Colors:
            refresh_color_table();
            break;
        case DisplayStartupStep::Windows:
            init_windows();
            break;
        case DisplayStartupStep::Graphics:
            change_graphics_mode(static_cast<GraphicsMode>(arg_graphics));
            break;
        case DisplayStartupStep::Background:
            change_bg_mode(current_bg_mode, true);
            break;
        }
    }
}
