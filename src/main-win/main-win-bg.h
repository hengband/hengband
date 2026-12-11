#pragma once
/*!
 * @file main-win-bg.h
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版の壁紙
 * @details プロセスに 1 つ。表示方法とファイルは ini とメニューが覚える。
 */

#include <filesystem>

#define NOMINMAX
#include <windows.h>

/*!
 * @brief 壁紙の表示方法
 * @details
 * ゲームは、下の `= 0` から `= 2` をユーザーの ini の `[Angband]` の `BackGround` に書く。次の起動では、その整数を読んで壁紙の表示方法を選ぶ。
 * 開発者がソースのこの整数を変えると、すでに ini を保存しているユーザーは、別の表示方法で起動する。
 */
enum class BackgroundMode {
    NONE = 0,
    ONE = 1,
    PRESET = 2,
};

/*!
 * @brief 壁紙の表示方法と画像を管理する
 * @details プロセスに 1 つ。無し以外は、覚えたファイルを change_mode() が読む。プリセット用の別画像は持たない。
 */
class AngbandWallpaper {
public:
    AngbandWallpaper(const AngbandWallpaper &) = delete;
    AngbandWallpaper(AngbandWallpaper &&) = delete;
    AngbandWallpaper &operator=(const AngbandWallpaper &) = delete;
    AngbandWallpaper &operator=(AngbandWallpaper &&) = delete;

    static AngbandWallpaper &get_instance();

    BackgroundMode get_mode() const;
    void set_mode(BackgroundMode new_mode);
    const std::filesystem::path &get_path() const;
    void set_path(const std::filesystem::path &file);

    void finalize();
    bool change_mode(BackgroundMode new_mode, bool show_error = false, bool force_redraw = false);
    void draw(HDC hdc, const RECT &rect);

private:
    AngbandWallpaper() = default;

    void delete_bitmap();
    bool load_bitmap(const std::filesystem::path &file);

    static AngbandWallpaper instance;

    HBITMAP bitmap = nullptr; //!< 表示中の壁紙
    BackgroundMode mode = BackgroundMode::NONE; //!< 壁紙の表示方法
    std::filesystem::path path; //!< 壁紙ファイル
};
