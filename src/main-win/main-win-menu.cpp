/*!
 * @file main-win-menu.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版のメニュー表示とメニューコマンド
 */

#include "main-win/main-win-menu.h"
#include "cmd-io/cmd-save.h"
#include "cmd-visual/cmd-draw.h"
#include "core/player-processor.h"
#include "core/score-file.h"
#include "core/score-util.h"
#include "core/special-internal-keys.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "io/files-util.h"
#include "io/record-play-movie.h"
#include "io/screen-util.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-game-start.h"
#include "main-win/main-win-menu-policy.h"
#include "main-win/main-win-menuitem.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-window-frame.h"
#include "main/sound-of-music.h"
#include "system/floor/floor-info.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include "util/angband-files.h"
#include "util/enum-converter.h"
#include "view/display-messages.h"
#include "view/display-scores.h"
#include "view/map-tile-layout.h"
#include "world/world.h"
#include <commdlg.h>

namespace {

constexpr UINT menu_item_disabled = MF_DISABLED | MF_GRAYED;

/*!
 * @brief メニュー項目の有効と無効を反映する
 * @param menu メインウィンドウのメニュー
 * @param command_id 項目の ID
 * @param enabled 有効にするとき true
 * @param disabled_flags 無効にするときのフラグ。項目によってグレー表示だけのものと、選択も止めるものがある
 */
void set_menu_enabled(HMENU menu, UINT command_id, bool enabled, UINT disabled_flags)
{
    EnableMenuItem(menu, command_id, MF_BYCOMMAND | (enabled ? MF_ENABLED : disabled_flags));
}

/*!
 * @brief メニュー項目のチェックを反映する
 * @param menu メインウィンドウのメニュー
 * @param command_id 項目の ID
 * @param checked チェックするとき true
 */
void set_menu_checked(HMENU menu, UINT command_id, bool checked)
{
    CheckMenuItem(menu, command_id, checked ? MF_CHECKED : MF_UNCHECKED);
}

/*!
 * @brief いまのゲーム状態から、メニュー表示の入力を作る
 * @return キャラクター、ターミナル、オプションの状態
 */
MenuSnapshot current_menu_snapshot()
{
    MenuSnapshot snapshot;
    const auto &session = AngbandSession::get_instance();
    snapshot.game_in_progress = session.game_in_progress();
    snapshot.movie_in_progress = session.movie_in_progress();
    snapshot.character_generated = AngbandWorld::get_instance().character_generated;
    snapshot.can_save = can_save;
    for (int i = 0; i < MAX_TERM_DATA; ++i) {
        snapshot.terms[i].visible = data[i].visible;
        snapshot.terms[i].position_fixed = data[i].posfix;
    }
    snapshot.keep_subwindows = SubwindowVisibility::get_instance().keeps_subwindows();
    snapshot.graphics_mode = i2enum<GraphicsMode>(arg_graphics);
    snapshot.original_terrain_double_size = original_tiles::double_map_size;
    snapshot.big_tile = arg_bigtile;
    snapshot.music = arg_music;
    snapshot.music_volume_index = arg_music_volume_table_index;
    snapshot.pause_music_when_inactive = AngbandMusic::get_instance().pauses_when_inactive();
    snapshot.sound = arg_sound;
    snapshot.sound_volume_index = arg_sound_volume_table_index;
    snapshot.background_mode = enum2i(AngbandWallpaper::get_instance().get_mode());
    return snapshot;
}

}

/*!
 * @brief Prepare the menus
 */
void setup_menus()
{
    static_assert(MENU_BACKGROUND_NONE == enum2i(BackgroundMode::NONE));
    static_assert(MENU_BACKGROUND_ONE == enum2i(BackgroundMode::ONE));
    static_assert(MENU_BACKGROUND_PRESET == enum2i(BackgroundMode::PRESET));
    HMENU hm = GetMenu(data[0].w);
    const auto appearance = current_menu_snapshot().appearance();

    set_menu_enabled(hm, IDM_FILE_NEW, appearance.file_new_enabled, menu_item_disabled);
    set_menu_enabled(hm, IDM_FILE_OPEN, appearance.file_open_enabled, menu_item_disabled);
    set_menu_enabled(hm, IDM_FILE_SAVE, appearance.file_save_enabled, menu_item_disabled);

    for (int i = 0; i < MAX_TERM_DATA; ++i) {
        const auto &term = appearance.terms[i];
        set_menu_checked(hm, IDM_WINDOW_VIS_0 + i, term.visible_checked);
        set_menu_enabled(hm, IDM_WINDOW_VIS_0 + i, true, menu_item_disabled);
        set_menu_enabled(hm, IDM_WINDOW_FONT_0 + i, term.font_enabled, menu_item_disabled);
        set_menu_checked(hm, IDM_WINDOW_POS_0 + i, term.position_checked);
        set_menu_enabled(hm, IDM_WINDOW_POS_0 + i, term.position_enabled, menu_item_disabled);
        set_menu_enabled(hm, IDM_WINDOW_I_WID_0 + i, term.increase_width_enabled, menu_item_disabled);
        set_menu_enabled(hm, IDM_WINDOW_D_WID_0 + i, term.decrease_width_enabled, menu_item_disabled);
        set_menu_enabled(hm, IDM_WINDOW_I_HGT_0 + i, term.increase_height_enabled, menu_item_disabled);
        set_menu_enabled(hm, IDM_WINDOW_D_HGT_0 + i, term.decrease_height_enabled, menu_item_disabled);
    }

    set_menu_checked(hm, IDM_WINDOW_KEEP_SUBWINDOWS, appearance.keep_subwindows_checked);
    set_menu_checked(hm, IDM_OPTIONS_NO_GRAPHICS, appearance.graphics_none_checked);
    set_menu_checked(hm, IDM_OPTIONS_OLD_GRAPHICS, appearance.graphics_original_checked);
    set_menu_checked(hm, IDM_OPTIONS_NEW_GRAPHICS, appearance.graphics_adam_bolt_checked);
    set_menu_checked(hm, IDM_OPTIONS_NEW2_GRAPHICS, appearance.graphics_hengband_checked);
    set_menu_checked(hm, IDM_OPTIONS_ORIGINAL_TERRAIN, appearance.graphics_original_terrain_checked);
    set_menu_checked(hm, IDM_OPTIONS_DOUBLE_MAP, appearance.double_map_checked);
    set_menu_enabled(hm, IDM_OPTIONS_DOUBLE_MAP, appearance.double_map_enabled, MF_GRAYED);
    set_menu_enabled(hm, IDM_OPTIONS_BIGTILE, appearance.big_tile_enabled, MF_GRAYED);
    set_menu_checked(hm, IDM_OPTIONS_BIGTILE, appearance.big_tile_checked);
    set_menu_checked(hm, IDM_OPTIONS_MUSIC, appearance.music_checked);
    CheckMenuRadioItem(hm, IDM_OPTIONS_MUSIC_VOLUME_100, IDM_OPTIONS_MUSIC_VOLUME_010,
        IDM_OPTIONS_MUSIC_VOLUME_100 + appearance.music_volume_index, MF_BYCOMMAND);
    set_menu_checked(hm, IDM_OPTIONS_MUSIC_PAUSE_INACTIVE, appearance.pause_music_checked);
    set_menu_checked(hm, IDM_OPTIONS_SOUND, appearance.sound_checked);
    CheckMenuRadioItem(hm, IDM_OPTIONS_SOUND_VOLUME_100, IDM_OPTIONS_SOUND_VOLUME_010,
        IDM_OPTIONS_SOUND_VOLUME_100 + appearance.sound_volume_index, MF_BYCOMMAND);
    set_menu_checked(hm, IDM_OPTIONS_NO_BG, appearance.background_none_checked);
    set_menu_checked(hm, IDM_OPTIONS_BG, appearance.background_one_checked);
    set_menu_checked(hm, IDM_OPTIONS_PRESET_BG, appearance.background_preset_checked);
    // TODO IDM_OPTIONS_PRESET_BG を有効にする
    EnableMenuItem(hm, IDM_OPTIONS_PRESET_BG, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
}

/*!
 * @brief Process a menu command
 */
void process_menus(PlayerType *player_ptr, int wCmd)
{
    auto &session = AngbandSession::get_instance();
    if (!session.accepts_commands()) {
        plog(_("まだ初期化中です...", "You cannot do that yet..."));
        return;
    }

    term_data *td;
    OPENFILENAMEW ofn{};
    const auto snapshot = current_menu_snapshot();
    const auto command = MenuCommand::from_id(wCmd);
    switch (command.kind) {
    case MenuCommandKind::None:
        break;
    case MenuCommandKind::FileNew: {
        const auto decision = snapshot.file_new();
        if (decision.action == MenuFileNew::Busy) {
            plog(decision.message());
        } else {
            session.start_game();
            savefile = "";
        }

        break;
    }
    case MenuCommandKind::FileOpen: {
        const auto decision = snapshot.file_open();
        if (decision.action == MenuFileOpen::Busy) {
            plog(decision.message());
        } else {
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = data[0].w;
            ofn.lpstrFilter = L"Save Files (*.)\0*\0";
            ofn.nFilterIndex = 1;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            const auto &filename = get_open_filename(&ofn, ANGBAND_DIR_SAVE, savefile, MAIN_WIN_MAX_PATH);
            if (filename) {
                savefile = *filename;
                validate_file(savefile);
                session.start_game();
            }
        }

        break;
    }
    case MenuCommandKind::FileSave: {
        const auto decision = snapshot.save_choice();
        if (decision.path != MenuSavePath::Save) {
            plog(decision.message());
            break;
        }

        msg_flag = false;
        do_cmd_save_game(player_ptr, false);
        break;
    }
    case MenuCommandKind::FileExit: {
        const auto decision = snapshot.exit_choice();
        switch (decision.path) {
        case MenuExitPath::RefuseNow:
            plog(decision.message());
            break;
        case MenuExitPath::LeaveGame: {
            msg_flag = false;
            auto &floor = *player_ptr->current_floor_ptr;
            floor.forget_lite();
            floor.forget_view();
            floor.forget_mon_lite();

            term_key_push(SPECIAL_KEY_QUIT);
            break;
        }
        case MenuExitPath::QuitProcess:
            quit("");
            break;
        }

        break;
    }
    case MenuCommandKind::FileScore: {
        const auto scores = read_score_file();
        if (!scores) {
            msg_print("Score file unavailable.");
        } else {
            screen_save();
            term_clear();
            display_scores(*scores, 0, MAX_HISCORES, -1, nullptr);
            screen_load();
            term_fresh();
        }

        break;
    }
    case MenuCommandKind::FileMovie: {
        const auto decision = snapshot.file_movie();
        if (decision.action == MenuFileMovie::Busy) {
            plog(decision.message());
        } else {
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = data[0].w;
            ofn.lpstrFilter = L"Angband Movie Files (*.amv)\0*.amv\0";
            ofn.nFilterIndex = 1;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
            const auto &filename = get_open_filename(&ofn, ANGBAND_DIR_USER, savefile, MAIN_WIN_MAX_PATH);
            if (filename) {
                savefile = *filename;
                prepare_browse_movie_without_path_build(savefile);
                session.start_movie();
            }
        }

        break;
    }
    case MenuCommandKind::HideMainWindow: {
        plog(command.message());
        break;
    }
    case MenuCommandKind::ToggleWindowVisible: {
        const auto i = command.index;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        if (!td->visible) {
            td->visible = true;
            ShowWindow(td->w, SW_SHOW);
            term_data_redraw(td);
        } else {
            td->visible = false;
            td->posfix = false;
            ShowWindow(td->w, SW_HIDE);
        }

        break;
    }
    case MenuCommandKind::ChangeFont: {
        const auto i = command.index;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        term_change_font(td);
        break;
    }
    case MenuCommandKind::ToggleWindowPosition: {
        const auto i = command.index;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        if (!td->posfix && td->visible) {
            td->posfix = true;
            term_window_pos(td, HWND_TOPMOST);
        } else {
            td->posfix = false;
            term_window_pos(td, data[0].w);
        }

        break;
    }
    case MenuCommandKind::ChangeTileSize: {
        const auto i = command.index;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        td->tile_wid += command.tile_width_delta;
        td->tile_hgt += command.tile_height_delta;
        term_getsize(td);
        term_window_resize(td);
        break;
    }
    case MenuCommandKind::ToggleKeepSubwindows: {
        SubwindowVisibility::get_instance().toggle_subwindows();
        break;
    }
    case MenuCommandKind::SetGraphics: {
        if (snapshot.changes_graphics_to(i2enum<GraphicsMode>(command.index))) {
            arg_graphics = static_cast<byte>(command.index);
            if (session.game_in_progress()) {
                do_cmd_redraw(player_ptr);
            }
        }
        break;
    }
    case MenuCommandKind::ToggleBigTile: {
        if (!snapshot.allows_bigtile_toggle()) {
            break;
        }
        td = &data[0];
        arg_bigtile = !arg_bigtile;
        rebuild_term(td);
        break;
    }
    case MenuCommandKind::ToggleDoubleMap: {
        if (!snapshot.allows_double_map_toggle()) {
            break;
        }
        original_tiles::double_map_size = !original_tiles::double_map_size;
        if (original_tiles::double_map_size && Graphics::get_instance().get_mode() == GraphicsMode::ORIGINAL_TERRAIN) {
            arg_bigtile = use_bigtile = true;
        }
        auto *previous = game_term;
        term_activate(&data[0].t);
        if (session.game_in_progress()) {
            resize_map();
            do_cmd_redraw(player_ptr);
        }
        term_activate(previous);
        break;
    }
    case MenuCommandKind::ToggleMusic: {
        arg_music = !arg_music;
        use_music = arg_music;
        if (!use_music) {
            AngbandMusic::get_instance().stop();
            break;
        }

        AngbandMusic::get_instance().init();
        if (session.game_in_progress()) {
            select_floor_music(player_ptr);
        }

        break;
    }
    case MenuCommandKind::SetMusicVolume: {
        arg_music_volume_table_index = command.index;
        if (use_music) {
            AngbandMusic::get_instance().set_volume(main_win_music::VOLUME_TABLE[arg_music_volume_table_index]);
        }
        break;
    }
    case MenuCommandKind::TogglePauseMusic: {
        auto &music = AngbandMusic::get_instance();
        music.set_pauses_when_inactive(!music.pauses_when_inactive());
        break;
    }
    case MenuCommandKind::OpenMusicDir: {
        const auto path = path_build(AngbandMusic::get_instance().get_directory(), "music.cfg");
        open_dir_in_explorer(path);
        break;
    }
    case MenuCommandKind::ToggleSound: {
        arg_sound = !arg_sound;
        AngbandSound::get_instance().change_mode(arg_sound);
        break;
    }
    case MenuCommandKind::SetSoundVolume: {
        arg_sound_volume_table_index = command.index;
        break;
    }
    case MenuCommandKind::OpenSoundDir: {
        const auto path = path_build(AngbandSound::get_instance().get_directory(), "sound.cfg");
        open_dir_in_explorer(path);
        break;
    }
    case MenuCommandKind::SetBackgroundNone: {
        AngbandWallpaper::get_instance().change_mode(BackgroundMode::NONE);
        break;
    }
    case MenuCommandKind::SetBackgroundPreset:
        // プリセットの画像は無く、項目は無効なので、表示は変えない
        break;
    case MenuCommandKind::SetBackgroundOne:
    case MenuCommandKind::OpenBackground: {
        auto &wallpaper = AngbandWallpaper::get_instance();
        if (command.kind == MenuCommandKind::SetBackgroundOne) {
            if (wallpaper.change_mode(BackgroundMode::ONE)) {
                break;
            }
            // 壁紙の設定に失敗した（ファイルが存在しない等）場合、壁紙に使うファイルを選択させる
        }

        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = data[0].w;
        ofn.lpstrFilter = L"Image Files (*.bmp;*.png;*.jpg;*.jpeg;)\0*.bmp;*.png;*.jpg;*.jpeg;\0";
        ofn.nFilterIndex = 1;
        ofn.lpstrTitle = _(L"壁紙を選んでね。", L"Choose wall paper.");
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
        const auto &filename = get_open_filename(&ofn, "", wallpaper.get_path(), MAIN_WIN_MAX_PATH);
        if (filename) {
            wallpaper.set_path(*filename);
            wallpaper.change_mode(BackgroundMode::ONE, true, true);
        }
        break;
    }
    case MenuCommandKind::DumpScreenHtml: {
        save_screen_as_html(data[0].w);
        break;
    }
    }
}
