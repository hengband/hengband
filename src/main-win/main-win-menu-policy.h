#pragma once
/*!
 * @file main-win-menu-policy.h
 * @brief メニュー項目の表示と、コマンドを実行してよいか
 * @details
 * windows.h はここには置かない。状態を持つ型が、表示と実行前の分岐を決める。
 * ダイアログ、セーブ、終了、ウィンドウの表示切替は呼び出し側に残す。
 */

#include "main-win/main-win-menuitem.h"

#include <array>

//! メニューが扱うターミナルの数。gameterm.h の MAX_TERM_DATA と同じ
constexpr int MENU_TERM_COUNT = 8;

//! graphics_mode の並び。graphics-win.h は windows.h を含むので、ここでは値だけを持つ
constexpr int MENU_GRAPHICS_NONE = 0;
constexpr int MENU_GRAPHICS_ORIGINAL = 1;
constexpr int MENU_GRAPHICS_ADAM_BOLT = 2;
constexpr int MENU_GRAPHICS_HENGBAND = 3;
constexpr int MENU_GRAPHICS_ORIGINAL_TERRAIN = 4;

//! bg_mode の並び。main-win-bg.h は windows.h を含むので、ここでは値だけを持つ
constexpr int MENU_BACKGROUND_NONE = 0;
constexpr int MENU_BACKGROUND_ONE = 1;
constexpr int MENU_BACKGROUND_PRESET = 2;

//! 1 つのターミナルに対する項目の、表示後の有効とチェック
struct MenuTermAppearance {
    bool visible_checked = false;
    bool font_enabled = false;
    bool position_checked = false;
    bool position_enabled = false;
    bool increase_width_enabled = false;
    bool decrease_width_enabled = false;
    bool increase_height_enabled = false;
    bool decrease_height_enabled = false;
};

//! メニュー表示を決めるときの、1 つのターミナルの状態
struct MenuTermState {
    bool visible = false;
    bool position_fixed = false;

    MenuTermAppearance appearance() const;
};

enum class MenuFileNew {
    Start,
    Busy,
};
enum class MenuFileOpen {
    Browse,
    Busy,
};
enum class MenuFileMovie {
    Browse,
    Busy,
};
enum class MenuSavePath {
    Save,
    RefuseIdle,
    RefuseNow,
};
enum class MenuExitPath {
    LeaveGame,
    QuitProcess,
    RefuseNow,
};

//! 新しいゲームを始めてよいか。拒否の文言はこの結果が持つ
struct MenuFileNewDecision {
    MenuFileNew action = MenuFileNew::Start;

    const char *message() const;
};

//! セーブファイルを開くダイアログへ進んでよいか
struct MenuFileOpenDecision {
    MenuFileOpen action = MenuFileOpen::Browse;

    const char *message() const;
};

//! ムービーを開くダイアログへ進んでよいか
struct MenuFileMovieDecision {
    MenuFileMovie action = MenuFileMovie::Browse;

    const char *message() const;
};

//! セーブしてよいか。拒否の文言は経路ごとに違う
struct MenuSaveDecision {
    MenuSavePath path = MenuSavePath::Save;

    const char *message() const;
};

//! 終了のしかた。拒否の文言は離脱を拒むときだけある
struct MenuExitDecision {
    MenuExitPath path = MenuExitPath::QuitProcess;

    const char *message() const;
};

//! メニューを開いたあとの項目の状態。プリセット壁紙は常に無効のまま
struct MenuAppearance {
    bool file_new_enabled = false;
    bool file_open_enabled = false;
    bool file_save_enabled = false;
    std::array<MenuTermAppearance, MENU_TERM_COUNT> terms{};
    bool keep_subwindows_checked = false;
    bool graphics_none_checked = false;
    bool graphics_original_checked = false;
    bool graphics_adam_bolt_checked = false;
    bool graphics_hengband_checked = false;
    bool graphics_original_terrain_checked = false;
    bool double_map_checked = false;
    bool double_map_enabled = false;
    bool big_tile_checked = false;
    bool big_tile_enabled = false;
    bool music_checked = false;
    int music_volume_index = 0;
    bool pause_music_checked = false;
    bool sound_checked = false;
    int sound_volume_index = 0;
    bool background_none_checked = false;
    bool background_one_checked = false;
    bool background_preset_checked = false;
};

//! メニュー表示と、実行前の分岐を決めるときのゲーム側の状態
struct MenuSnapshot {
    bool game_in_progress = false;
    bool movie_in_progress = false;
    bool character_generated = false;
    bool can_save = false;
    std::array<MenuTermState, MENU_TERM_COUNT> terms{};
    bool keep_subwindows = false;
    int graphics_mode = MENU_GRAPHICS_NONE;
    bool original_terrain_double_size = false;
    bool big_tile = false;
    bool music = false;
    int music_volume_index = 0;
    bool pause_music_when_inactive = false;
    bool sound = false;
    int sound_volume_index = 0;
    int background_mode = MENU_BACKGROUND_NONE;

    MenuAppearance appearance() const;
    MenuFileNewDecision file_new() const;
    MenuFileOpenDecision file_open() const;
    MenuFileMovieDecision file_movie() const;
    MenuSaveDecision save_choice() const;
    MenuExitDecision exit_choice() const;
    bool allows_bigtile_toggle() const;
    bool allows_double_map_toggle() const;
    bool changes_graphics_to(int requested_mode) const;

private:
    bool session_busy() const;
    bool generated_game() const;
};

//! メニューコマンドの種類。ダイアログを開くかどうかは呼び出し側が決める
enum class MenuCommandKind {
    None,
    FileNew,
    FileOpen,
    FileSave,
    FileExit,
    FileScore,
    FileMovie,
    HideMainWindow,
    ToggleWindowVisible,
    ChangeFont,
    ToggleWindowPosition,
    ChangeTileSize,
    ToggleKeepSubwindows,
    SetGraphics,
    ToggleBigTile,
    ToggleDoubleMap,
    ToggleMusic,
    SetMusicVolume,
    TogglePauseMusic,
    OpenMusicDir,
    ToggleSound,
    SetSoundVolume,
    OpenSoundDir,
    SetBackgroundNone,
    SetBackgroundPreset,
    SetBackgroundOne,
    OpenBackground,
    DumpScreenHtml,
};

//! 分類したコマンド。index はターミナル番号、音量、またはグラフィクスのモード
struct MenuCommand {
    MenuCommandKind kind = MenuCommandKind::None;
    int index = 0;
    int tile_width_delta = 0;
    int tile_height_delta = 0;

    static MenuCommand from_id(int command_id);
    const char *message() const;
};
