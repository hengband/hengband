#pragma once
/*!
 * @file main-win-term.h
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版固有実装(ターミナル)ヘッダ
 */

#include "term/z-term.h"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief 描画に使う色と、カーソルの黄色いブラシ
 * @details プロセスに 1 つ。色は refresh() が作り、ブラシはウィンドウ作成のあとで作る。
 */
class AngbandTermColors {
public:
    AngbandTermColors(const AngbandTermColors &) = delete;
    AngbandTermColors(AngbandTermColors &&) = delete;
    AngbandTermColors &operator=(const AngbandTermColors &) = delete;
    AngbandTermColors &operator=(AngbandTermColors &&) = delete;

    static AngbandTermColors &get_instance();

    COLORREF color_at(int index) const;
    HBRUSH cursor_brush() const;
    void refresh();
    void create_cursor_brush();
    void finalize();

private:
    AngbandTermColors() = default;

    static AngbandTermColors instance;

    std::array<COLORREF, 256> colors{}; //!< 色テーブルから作った色
    HBRUSH yellow_brush = nullptr; //!< カーソル用の黄色いブラシ
};

/*!
 * @brief ダブルバッファリング
 */
class double_buffering {
public:
    double_buffering()
        : display(NULL)
        , bitmap(NULL)
        , offscreen(NULL)
    {
    }

    HDC get_hdc(HWND);
    bool render(const RECT &rect);
    void dispose_offscreen();

protected:
    HDC display;
    HBITMAP bitmap;
    HDC offscreen;
};

/*!
 * @struct term_data
 * @brief ターミナル情報構造体 / Extra "term" data
 * @details
 * <p>
 * pos_x / pos_y は各ターミナルの左上点座標を指す。
 * </p>
 * <p>
 * tile_wid / tile_hgt は[ウィンドウ]メニューのタイルの幅/高さを～を
 * 1ドットずつ調整するステータスを指す。
 * また、フォントを変更すると都度自動調整される。
 * </p>
 * <p>
 * Note the use of "font_want" for the names of the font file requested by
 * the user.
 * </p>
 */
struct term_data {
    term_type t{};
    std::wstring name{};
    HWND w{};
    DWORD dwStyle{};
    DWORD dwExStyle{};

    int rows{}; //!< ターミナルの行数
    int cols{}; //!< ターミナルの桁数

    uint32_t pos_x{}; //!< ターミナルの左上X座標
    uint32_t pos_y{}; //!< ターミナルの左上Y座標
    uint32_t size_wid{}; //!< ウィンドウの幅
    uint32_t size_hgt{}; //!< ウィンドウの高さ
    uint32_t size_ow1{}; //!< クライアント領域の左余白
    uint32_t size_oh1{}; //!< クライアント領域の上余白
    uint32_t size_ow2{}; //!< クライアント領域の右余白
    uint32_t size_oh2{}; //!< クライアント領域の下余白

    bool size_hack{};
    bool visible{};
    std::string font_want = "";
    HFONT font_id{};
    int font_wid{}; //!< フォント横幅
    int font_hgt{}; //!< フォント縦幅
    int tile_wid{}; //!< タイル横幅
    int tile_hgt{}; //!< タイル縦幅

    LOGFONTW lf{};

    bool posfix{};

    term_data() = default; //!< デフォルトコンストラクタ
    term_data(const term_data &) = delete; //!< コピー禁止
    term_data &operator=(term_data &) = delete; //!< 代入演算子禁止
    term_data &operator=(term_data &&) = default; //!< move代入

    double_buffering graphics{};
    /*!
     * @brief オフスクリーンHDC取得
     * @return HDC
     */
    HDC get_hdc()
    {
        return graphics.get_hdc(this->w);
    };
    /*!
     * @brief WM_PAINTでの描画が必要になる領域を設定する.
     * @param lpRect 更新領域。NULLの場合はクライアント領域全体の描画が必要。
     */
    void refresh(const RECT *lpRect = NULL)
    {
        InvalidateRect(this->w, lpRect, FALSE);
    };
    /*!
     * @brief オフスクリーン内容を表示画面に描画する
     * @param rect 描画領域
     * @retval true 描画した
     * @retval false 描画なし（オフスクリーンが存在しない等）
     */
    bool render(const RECT &rect)
    {
        return graphics.render(rect);
    };
    /*!
     * @brief オフスクリーンを破棄する
     * @details
     * リサイズ時にはオフスクリーンを破棄して
     * 呼び出し元で画面の再描画を行う必要がある。
     */
    void dispose_offscreen()
    {
        graphics.dispose_offscreen();
    };
};

void term_inversed_area(HWND hWnd, int x, int y, int w, int h);
int term_curs_win(int column, int row);
int term_bigcurs_win(int column, int row);
int term_wipe_win(int column, int row, int cell_count);
int term_text_win(int column, int row, int cell_count, uint8_t color, std::string_view text);
int term_pict_win(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters, const std::vector<uint8_t> &background_attributes, std::string_view background_characters);
