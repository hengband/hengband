#pragma once
/*!
 * @file graphics-win.h
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版のタイル読み込みとモード管理
 */

#include "main-win/graphics-mode.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <tl/optional.hpp>

#define NOMINMAX
#include <windows.h>

/*!
 * @struct tile_info
 * @brief タイル1枚分のビットマップと寸法
 */
struct tile_info {
    HANDLE hBitmap = NULL;
    HANDLE hBitmapMask = NULL;
    BYTE CellWidth = 0;
    BYTE CellHeight = 0;
    BYTE TileWidth = 0;
    BYTE TileHeight = 0;
    INT OffsetX = 0;
    INT OffsetY = 0;

    virtual ~tile_info()
    {
        delete_bitmap();
    }

    void delete_bitmap()
    {
        if (hBitmap) {
            DeleteObject(hBitmap);
            hBitmap = NULL;
        }

        if (hBitmapMask) {
            DeleteObject(hBitmapMask);
            hBitmapMask = NULL;
        }
    }
};

/*!
 * @brief グラフィクスのモードとタイルを管理する
 * @details プロセスに 1 つ。画像のディレクトリは起動時に set_tile_directory() で覚える。
 */
class Graphics {
public:
    Graphics(const Graphics &) = delete;
    Graphics(Graphics &&) = delete;
    Graphics &operator=(const Graphics &) = delete;
    Graphics &operator=(Graphics &&) = delete;

    static Graphics &get_instance();
    static HBITMAP read_graphic(const std::filesystem::path &path);

    void set_tile_directory(const std::filesystem::path &directory);
    GraphicsMode get_mode() const;
    GraphicsMode change_graphics(GraphicsMode mode);
    const tile_info &get_tile_info() const;
    void init();
    void finalize();

private:
    //! モードに対応するタイルファイルと寸法
    struct TileSpec {
        uint8_t cell_width = 0;
        uint8_t cell_height = 0;
        uint8_t tile_width = 0;
        uint8_t tile_height = 0;
        int offset_x = 0;
        int offset_y = 0;
        std::string file_name;
        std::string mask_name;
        std::string_view graf_name;
    };

    //! タイルファイルを読めたか
    enum class TileLoad : uint8_t {
        LOADED,
        MAIN_FAILED,
        MASK_FAILED,
    };

    Graphics() = default;

    static Graphics instance;
    static bool gdi_plus_started;
    static ULONG_PTR gdiplus_token;

    static void start_gdi_plus();
    static void shutdown_gdi_plus();
    static HBITMAP readable_actor_bitmap(HBITMAP original);

    void clear_tile_catalogs();
    tl::optional<TileSpec> tile_spec_for(GraphicsMode mode);
    TileLoad load_tile(GraphicsMode mode, const TileSpec &spec);
    void prepare_original_terrain();
    GraphicsMode use_ascii();

    GraphicsMode current_graphics_mode = GraphicsMode::NONE; //!< 今のタイルモード
    tile_info current_tile{}; //!< 今のタイル画像
    std::filesystem::path tile_directory; //!< タイル画像のディレクトリ
};
