#pragma once
/*!
 * @file main-win-term-hook.h
 * @brief セル描画以外のターミナルフック
 * @details
 * windows.h はここには置かない。色の反映、効果音、音楽、待ち、画面消去、
 * グラフィクスへの追従と、それらを繋ぐ登録は .cpp に置く。
 */

#include "main-win/graphics-mode.h"
#include <cstddef>
#include <cstdint>
#include <string_view>

struct term_data;

//! 文章フックが描画関数へ渡す範囲。日本語版は終端まで、英語版はマス数ぶん
class TermTextSpan {
public:
    /*!
     * @brief 文章とマス数を覚える
     * @param source 終端までの文章。終端より前の NUL を含めるときは、その長さの string_view を渡す
     * @param cell_count マス数。英語版の範囲に使う
     */
    TermTextSpan(const std::string_view source, const int cell_count)
        : text(source)
        , cells(cell_count)
    {
    }

    /*!
     * @brief 描画関数へ渡す文章の範囲を返す
     * @return 日本語版は終端まで。英語版はマス数ぶん
     * @details 判定はこの関数の中で 1 回だけ行う。
     */
    std::string_view view() const
    {
#ifdef JP
        const auto end = this->text.find('\0');
        if (end == std::string_view::npos) {
            return this->text;
        }
        return this->text.substr(0, end);
#else
        return this->text.substr(0, static_cast<std::size_t>(this->cells));
#endif
    }

private:
    std::string_view text;
    int cells;
};

//! オリジナル地形の倍寸法が、ビッグタイルを強制するか
class OriginalTerrainBigtile {
public:
    /*!
     * @brief グラフィクスのモードと倍寸法を覚える
     * @param mode 変更後のモード
     * @param double_size original_tiles::double_map_size
     */
    OriginalTerrainBigtile(const GraphicsMode mode, const bool double_size)
        : tile_mode(mode)
        , double_map_size(double_size)
    {
    }

    /*!
     * @brief ビッグタイルを強制するか
     * @return オリジナル地形で、倍寸法のとき true
     */
    bool forces_bigtile() const
    {
        return this->tile_mode == GraphicsMode::ORIGINAL_TERRAIN && this->double_map_size;
    }

private:
    GraphicsMode tile_mode;
    bool double_map_size;
};

void refresh_color_table();
void change_graphics_mode(const GraphicsMode mode);
void term_data_link(term_data *td);
