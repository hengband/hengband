/*!
 * @file graphics-win.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版のタイル読み込みとモード管理
 */

#include "main-win/graphics-win.h"
#include "main-win/main-win-utils.h"
#include "system/system-variables.h"
#include "util/angband-files.h"
#include "view/original-item-catalog.h"
#include "view/original-monster-catalog.h"
#include "view/original-tiles.h"
#include <cstring>
#include <fmt/format.h>
#include <gdiplus.h>
#include <vector>

bool Graphics::gdi_plus_started = false;
ULONG_PTR Graphics::gdiplus_token{};
Graphics Graphics::instance;

/*!
 * @brief プロセスで唯一のグラフィクス管理を返す
 * @return タイルのモードと画像
 */
Graphics &Graphics::get_instance()
{
    return instance;
}

/*!
 * @brief GDI+ を起動する
 * @details 画像を読む前に済ませる。既に起動していれば何もしない。
 */
void Graphics::start_gdi_plus()
{
    if (gdi_plus_started) {
        return;
    }

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&gdiplus_token, &gdiplusStartupInput, NULL);
    gdi_plus_started = true;
}

/*!
 * @brief GDI+ を止める
 * @details 起動していないときは何もしない。
 */
void Graphics::shutdown_gdi_plus()
{
    if (!gdi_plus_started) {
        return;
    }

    Gdiplus::GdiplusShutdown(gdiplus_token);
    gdi_plus_started = false;
}

/*!
 * @brief 画像ファイルから GDI のビットマップを作る
 * @param path 画像ファイル
 * @return ビットマップ。読めないときは NULL
 * @details BMP、ICON、GIF、JPEG、Exif、PNG、TIFF、WMF、EMF を読む。
 */
HBITMAP Graphics::read_graphic(const std::filesystem::path &path)
{
    start_gdi_plus();
    Gdiplus::Bitmap bitmap(to_wchar(path.string()).wc_str());
    COLORREF bgcolor = RGB(0x00, 0x00, 0x00);
    HBITMAP result = NULL;
    bitmap.GetHBITMAP(bgcolor, &result);
    return result;
}

/*!
 * @brief 地形タイルの人物を、読める画像へ一度だけ補正する
 * @param original 補正前のビットマップ
 * @return 補正したビットマップ。幅が 512 でない、または補正できないときは nullptr
 * @details 描画では補正後の画像とタイル番号を使う。元ファイルと地形・アイテムの画素は変えない。
 */
HBITMAP Graphics::readable_actor_bitmap(HBITMAP original)
{
    BITMAP bitmap{};
    if (GetObject(original, static_cast<int>(sizeof(bitmap)), &bitmap) != static_cast<int>(sizeof(bitmap)) || bitmap.bmWidth != 512 || bitmap.bmHeight <= 0) {
        return nullptr;
    }
    const auto width = static_cast<int>(bitmap.bmWidth);
    const auto height = static_cast<int>(bitmap.bmHeight);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    const auto dc = GetDC(nullptr);
    if (!dc) {
        return nullptr;
    }
    std::vector<uint32_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height));
    if (GetDIBits(dc, original, 0, static_cast<UINT>(height), pixels.data(), &info, DIB_RGB_COLORS) != height ||
        !original_tiles::make_image_readable(pixels, width, height)) {
        ReleaseDC(nullptr, dc);
        return nullptr;
    }
    void *bits = nullptr;
    const auto result = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (result && bits) {
        std::memcpy(bits, pixels.data(), pixels.size() * sizeof(uint32_t));
    }
    ReleaseDC(nullptr, dc);
    return result;
}

/*!
 * @brief 今のタイルを消し、追加画像の有無を戻す
 */
void Graphics::clear_tile_catalogs()
{
    this->current_tile.delete_bitmap();
    original_tiles::catalog_available = false;
    original_tiles::monster_catalog_available = false;
    original_tiles::monster_catalog_missing_frames.set();
}

/*!
 * @brief 文字描画に戻す
 * @return なしのモード
 */
GraphicsMode Graphics::use_ascii()
{
    ANGBAND_GRAF = "ascii";
    this->current_graphics_mode = GraphicsMode::NONE;
    return this->current_graphics_mode;
}

/*!
 * @brief モードに対応するタイルファイルと寸法を返す
 * @param mode 要求されたモード
 * @return タイルファイル。文字描画のときは空
 * @details モードと ANGBAND_GRAF は書き替えない。失敗の決定は change_graphics() が行う。
 */
tl::optional<Graphics::TileSpec> Graphics::tile_spec_for(GraphicsMode mode)
{
    TileSpec spec{};
    if (mode == GraphicsMode::ORIGINAL) {
        spec.cell_width = uint8_t{ 8 };
        spec.cell_height = uint8_t{ 8 };
        spec.tile_width = uint8_t{ 8 };
        spec.tile_height = uint8_t{ 8 };
        spec.file_name = "8X8.BMP";
        spec.graf_name = "old";
        return spec;
    }

    if (mode == GraphicsMode::ADAM_BOLT) {
        spec.cell_width = uint8_t{ 16 };
        spec.cell_height = uint8_t{ 16 };
        spec.tile_width = uint8_t{ 16 };
        spec.tile_height = uint8_t{ 16 };
        spec.file_name = "16X16.BMP";
        spec.mask_name = "mask.bmp";
        spec.graf_name = "new";
        return spec;
    }

    if (mode == GraphicsMode::HENGBAND) {
        spec.cell_width = uint8_t{ 32 };
        spec.cell_height = uint8_t{ 32 };
        spec.tile_width = uint8_t{ 32 };
        spec.tile_height = uint8_t{ 32 };
        spec.file_name = "32X32.BMP";
        spec.mask_name = "mask32.bmp";
        spec.graf_name = "ne2";
        return spec;
    }

    if (mode == GraphicsMode::ORIGINAL_TERRAIN) {
        spec.cell_width = uint8_t{ 32 };
        spec.cell_height = uint8_t{ 32 };
        spec.tile_width = uint8_t{ 32 };
        spec.tile_height = uint8_t{ 32 };
        spec.file_name = "original32.png";
        spec.graf_name = "original32";
        return spec;
    }

    return {};
}

/*!
 * @brief 元地形タイルの追加画像を探し、人物を読める画像へ補正する
 * @details 大きさを取れなければ追加画像は無いものとする。
 */
void Graphics::prepare_original_terrain()
{
    BITMAP dimensions{};
    const auto bitmap = static_cast<HBITMAP>(this->current_tile.hBitmap);
    if (GetObject(bitmap, static_cast<int>(sizeof(dimensions)), &dimensions) == static_cast<int>(sizeof(dimensions))) {
        original_tiles::detect_catalogs(dimensions.bmWidth, dimensions.bmHeight);
    } else {
        original_tiles::detect_catalogs(0, 0);
    }

    if (const auto readable = readable_actor_bitmap(bitmap)) {
        DeleteObject(this->current_tile.hBitmap);
        this->current_tile.hBitmap = readable;
    }
}

/*!
 * @brief タイル画像と、あればマスクを読む
 * @param mode 要求されたモード
 * @param spec ファイル名と寸法
 * @return 本体を読めたとき LOADED。本体が読めないときは MAIN_FAILED。マスクが読めないときは本体を残して MASK_FAILED
 * @details モードと ANGBAND_GRAF は書き替えない。
 */
Graphics::TileLoad Graphics::load_tile(GraphicsMode mode, const TileSpec &spec)
{
    const auto path = path_build(this->tile_directory, spec.file_name);
    this->current_tile.hBitmap = read_graphic(path);
    if (!this->current_tile.hBitmap) {
        plog(fmt::format(_("ビットマップ '{}' を読み込めません。", "Cannot read bitmap file '{}'"), spec.file_name));
        return TileLoad::MAIN_FAILED;
    }

    if (mode == GraphicsMode::ORIGINAL_TERRAIN) {
        this->prepare_original_terrain();
    }

    this->current_tile.CellWidth = spec.cell_width;
    this->current_tile.CellHeight = spec.cell_height;
    this->current_tile.TileWidth = spec.tile_width;
    this->current_tile.TileHeight = spec.tile_height;
    this->current_tile.OffsetX = spec.offset_x;
    this->current_tile.OffsetY = spec.offset_y;
    if (spec.mask_name.empty()) {
        return TileLoad::LOADED;
    }

    const auto path_mask = path_build(this->tile_directory, spec.mask_name);
    this->current_tile.hBitmapMask = read_graphic(path_mask);
    if (this->current_tile.hBitmapMask) {
        return TileLoad::LOADED;
    }

    plog(fmt::format(_("ビットマップ '{}' を読み込めません。", "Cannot read bitmap file '{}'"), spec.mask_name));
    return TileLoad::MASK_FAILED;
}

/*!
 * @brief 指定モードのタイルに変える
 * @param mode 要求されたモード
 * @return 変更後のモード。失敗したときはなし
 */
GraphicsMode Graphics::change_graphics(GraphicsMode mode)
{
    if (this->current_graphics_mode == mode) {
        return this->current_graphics_mode;
    }

    this->clear_tile_catalogs();
    const auto spec = this->tile_spec_for(mode);
    if (!spec) {
        return this->use_ascii();
    }

    switch (this->load_tile(mode, *spec)) {
    case TileLoad::LOADED:
        ANGBAND_GRAF = spec->graf_name;
        this->current_graphics_mode = mode;
        return mode;
    case TileLoad::MAIN_FAILED:
        this->current_tile.delete_bitmap();
        return this->use_ascii();
    case TileLoad::MASK_FAILED:
        return this->use_ascii();
    default:
        return this->use_ascii();
    }
}

/*!
 * @brief 現在のモードを返す
 * @return 現在のモード
 */
GraphicsMode Graphics::get_mode() const
{
    return this->current_graphics_mode;
}

/*!
 * @brief 現在のタイル画像を返す
 * @return タイルのビットマップと寸法
 */
const tile_info &Graphics::get_tile_info() const
{
    return this->current_tile;
}

/*!
 * @brief タイル画像のディレクトリを覚える
 * @param directory xtra/graf のパス
 */
void Graphics::set_tile_directory(const std::filesystem::path &directory)
{
    this->tile_directory = directory;
}

/*!
 * @brief GDI+ を起動する
 * @details 画像を読むときにも起動する。先に済ませたいときに呼ぶ。
 */
void Graphics::init()
{
    start_gdi_plus();
}

/*!
 * @brief タイルのビットマップを消し、GDI+ を止める
 * @details プロセス終了の前に一度だけ呼ぶ。
 */
void Graphics::finalize()
{
    this->current_tile.delete_bitmap();
    shutdown_gdi_plus();
}
