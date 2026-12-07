#pragma once
/*!
 * @file graphics-mode.h
 * @brief タイル描画のモード
 * @details
 * windows.h はここには置かない。数値は ini とメニューが保存している番号なので変えない。
 * タイルの読み込みは graphics-win.h に残す。
 */

#include <cstdint>

//! タイル描画のモード
enum class GraphicsMode : uint8_t {
    NONE = 0, //!< なし
    ORIGINAL = 1, //!< 旧タイル
    ADAM_BOLT = 2, //!< Adam Bolt のタイル
    HENGBAND = 3, //!< 変愚蛮怒のタイル
    ORIGINAL_TERRAIN = 4, //!< オリジナル地形 32x32
};
