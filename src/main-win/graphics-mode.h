#pragma once
/*!
 * @file graphics-mode.h
 * @date 2026/12/12
 * @author Hourier
 * @brief タイル描画のモード
 * @details
 * windows.h はここには置かない。
 * タイルの読み込みは graphics-win.h に残す。
 * ゲームは、下の `= 0` から `= 4` をユーザーの ini の `[Angband]` の `Graphics` に書く。次の起動では、その整数を読んで描画モードを選ぶ。
 * 開発者がソースのこの整数を変えると、すでに ini を保存しているユーザーは、別の描画モードで起動する。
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
