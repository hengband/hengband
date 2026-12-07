#pragma once
/*!
 * @file main-win-term-hook.h
 * @brief セル描画以外のターミナルフック
 * @details
 * windows.h はここには置かない。色の反映、効果音、音楽、待ち、画面消去、
 * グラフィクスへの追従と、それらを繋ぐ登録は .cpp に置く。
 */

#include <cstdint>
#include <string_view>

enum class GraphicsMode : uint8_t;
struct term_data;

//! 文章フックが描画関数へ渡す範囲。日本語版は終端まで、英語版はマス数ぶん
class TermTextSpan {
public:
    TermTextSpan(std::string_view source, int cell_count);

    std::string_view view() const;

private:
    std::string_view text;
    int cells;
};

//! オリジナル地形の倍寸法が、ビッグタイルを強制するか
class OriginalTerrainBigtile {
public:
    OriginalTerrainBigtile(GraphicsMode mode, bool double_size);

    bool forces_bigtile() const;

private:
    GraphicsMode tile_mode;
    bool double_map_size;
};

void refresh_color_table();
void change_graphics_mode(const GraphicsMode mode);
void term_data_link(term_data *td);
