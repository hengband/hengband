#pragma once
/*!
 * @file main-win-window-creation.h
 * @brief ウィンドウを作る順番と、作ったあとの表示の決め方
 * @details windows.h はここには置かない。CreateWindow と ShowWindow は呼び出し側に残す。
 */

#include "system/gamevalue.h"
#include <array>
#include <string_view>

//! サブウィンドウを、自分の位置に置くか最前面に置くか
enum class SubWindowZOrder {
    OwnWindow,
    Topmost,
};

//! サブウィンドウを作ったあとに行う表示
struct SubWindowPresentation {
    bool show = false;
    bool activate = false;
    SubWindowZOrder z_order{};
};

//! 表示と位置固定から、サブウィンドウを作ったあとの表示を決める
class SubWindowPresentationPlan {
public:
    SubWindowPresentationPlan(const bool shown, const bool fixed);

    SubWindowPresentation presentation() const;

private:
    bool visible;
    bool position_fixed;
};

//! タイルの幅と高さ
struct TilePixels {
    int width = 0;
    int height = 0;
};

//! タイル寸法が無いときに、フォント寸法を使う
class TileSizeFallback {
public:
    TileSizeFallback(const int requested_tile_width, const int requested_tile_height, const int measured_font_width, const int measured_font_height);

    TilePixels pixels() const;

private:
    int tile_width;
    int tile_height;
    int font_width;
    int font_height;
};

//! ターミナルのフォントの文字セット
enum class TerminalFontCharset {
    ShiftJis,
    Default,
};

//! 言語から、ターミナルのフォントの文字セットを決める
class TerminalFont {
public:
    static TerminalFontCharset charset();
};

//! メインウィンドウのタイトル。Windows API へは .data() で渡す
class MainWindowTitle {
public:
    explicit MainWindowTitle(std::wstring_view english_name);

    std::wstring_view text() const;

private:
    std::wstring_view window_name;
};

//! ウィンドウを作る順番。サブは大きい番号から、最後がメイン
class WindowCreationOrder {
public:
    /*!
     * @brief ウィンドウを作る順番を返す
     * @return サブは大きい番号から 1 まで。最後がメインの 0
     * @details ヘッダで定義する。std::array を別の翻訳単位から返すと C4686 になる
     */
    static constexpr std::array<int, MAX_TERM_DATA> indices()
    {
        std::array<int, MAX_TERM_DATA> order{};
        for (auto step = 0; step < MAX_TERM_DATA; ++step) {
            order[static_cast<std::size_t>(step)] = MAX_TERM_DATA - 1 - step;
        }
        return order;
    }
};
