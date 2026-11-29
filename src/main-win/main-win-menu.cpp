/*!
 * @file main-win-menu.cpp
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
#include "main-win/main-win-menuitem.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-utils.h"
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

/*!
 * @brief Prepare the menus
 */
void setup_menus()
{
    HMENU hm = GetMenu(data[0].w);

    if (AngbandWorld::get_instance().character_generated) {
        EnableMenuItem(hm, IDM_FILE_NEW, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        EnableMenuItem(hm, IDM_FILE_OPEN, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        EnableMenuItem(hm, IDM_FILE_SAVE, MF_BYCOMMAND | MF_ENABLED);
    } else {
        EnableMenuItem(hm, IDM_FILE_NEW, MF_BYCOMMAND | MF_ENABLED);
        EnableMenuItem(hm, IDM_FILE_OPEN, MF_BYCOMMAND | MF_ENABLED);
        EnableMenuItem(hm, IDM_FILE_SAVE, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        EnableMenuItem(hm, IDM_WINDOW_VIS_0 + i, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        CheckMenuItem(hm, IDM_WINDOW_VIS_0 + i, (data[i].visible ? MF_CHECKED : MF_UNCHECKED));
        EnableMenuItem(hm, IDM_WINDOW_VIS_0 + i, MF_BYCOMMAND | MF_ENABLED);
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        EnableMenuItem(hm, IDM_WINDOW_FONT_0 + i, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);

        if (data[i].visible) {
            EnableMenuItem(hm, IDM_WINDOW_FONT_0 + i, MF_BYCOMMAND | MF_ENABLED);
        }
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        EnableMenuItem(hm, IDM_WINDOW_POS_0 + i, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        CheckMenuItem(hm, IDM_WINDOW_POS_0 + i, (data[i].posfix ? MF_CHECKED : MF_UNCHECKED));
        if (data[i].visible) {
            EnableMenuItem(hm, IDM_WINDOW_POS_0 + i, MF_BYCOMMAND | MF_ENABLED);
        }
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        EnableMenuItem(hm, IDM_WINDOW_I_WID_0 + i, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        if (data[i].visible) {
            EnableMenuItem(hm, IDM_WINDOW_I_WID_0 + i, MF_BYCOMMAND | MF_ENABLED);
        }
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        EnableMenuItem(hm, IDM_WINDOW_D_WID_0 + i, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        if (data[i].visible) {
            EnableMenuItem(hm, IDM_WINDOW_D_WID_0 + i, MF_BYCOMMAND | MF_ENABLED);
        }
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        EnableMenuItem(hm, IDM_WINDOW_I_HGT_0 + i, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        if (data[i].visible) {
            EnableMenuItem(hm, IDM_WINDOW_I_HGT_0 + i, MF_BYCOMMAND | MF_ENABLED);
        }
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        EnableMenuItem(hm, IDM_WINDOW_D_HGT_0 + i, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);

        if (data[i].visible) {
            EnableMenuItem(hm, IDM_WINDOW_D_HGT_0 + i, MF_BYCOMMAND | MF_ENABLED);
        }
    }
    CheckMenuItem(hm, IDM_WINDOW_KEEP_SUBWINDOWS, (keep_subwindows ? MF_CHECKED : MF_UNCHECKED));

    CheckMenuItem(hm, IDM_OPTIONS_NO_GRAPHICS, (arg_graphics == enum2i(graphics_mode::GRAPHICS_NONE) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_OLD_GRAPHICS, (arg_graphics == enum2i(graphics_mode::GRAPHICS_ORIGINAL) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_NEW_GRAPHICS, (arg_graphics == enum2i(graphics_mode::GRAPHICS_ADAM_BOLT) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_NEW2_GRAPHICS, (arg_graphics == enum2i(graphics_mode::GRAPHICS_HENGBAND) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_ORIGINAL_TERRAIN, (arg_graphics == enum2i(graphics_mode::GRAPHICS_ORIGINAL_TERRAIN) ? MF_CHECKED : MF_UNCHECKED));
    const auto original_mode = arg_graphics == enum2i(graphics_mode::GRAPHICS_ORIGINAL_TERRAIN);
    CheckMenuItem(hm, IDM_OPTIONS_DOUBLE_MAP, (original_mode && original_tiles::double_map_size ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(hm, IDM_OPTIONS_DOUBLE_MAP, MF_BYCOMMAND | (original_mode ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hm, IDM_OPTIONS_BIGTILE, MF_BYCOMMAND | (original_mode && original_tiles::double_map_size ? MF_GRAYED : MF_ENABLED));
    CheckMenuItem(hm, IDM_OPTIONS_BIGTILE, (arg_bigtile ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_MUSIC, (arg_music ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuRadioItem(hm, IDM_OPTIONS_MUSIC_VOLUME_100, IDM_OPTIONS_MUSIC_VOLUME_010,
        IDM_OPTIONS_MUSIC_VOLUME_100 + arg_music_volume_table_index, MF_BYCOMMAND);
    CheckMenuItem(hm, IDM_OPTIONS_MUSIC_PAUSE_INACTIVE, (use_pause_music_inactive ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_SOUND, (arg_sound ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuRadioItem(hm, IDM_OPTIONS_SOUND_VOLUME_100, IDM_OPTIONS_SOUND_VOLUME_010,
        IDM_OPTIONS_SOUND_VOLUME_100 + arg_sound_volume_table_index, MF_BYCOMMAND);
    CheckMenuItem(hm, IDM_OPTIONS_NO_BG, ((current_bg_mode == bg_mode::BG_NONE) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_BG, ((current_bg_mode == bg_mode::BG_ONE) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hm, IDM_OPTIONS_PRESET_BG, ((current_bg_mode == bg_mode::BG_PRESET) ? MF_CHECKED : MF_UNCHECKED));
    // TODO IDM_OPTIONS_PRESET_BG を有効にする
    EnableMenuItem(hm, IDM_OPTIONS_PRESET_BG, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
}

/*!
 * @brief Process a menu command
 */
void process_menus(PlayerType *player_ptr, int wCmd)
{
    if (!initialized) {
        plog(_("まだ初期化中です...", "You cannot do that yet..."));
        return;
    }

    term_data *td;
    OPENFILENAMEW ofn{};
    switch (wCmd) {
    case IDM_FILE_NEW: {
        if (game_in_progress || movie_in_progress) {
            plog(_("プレイ中は新しいゲームを始めることができません！", "You can't start a new game while you're still playing!"));
        } else {
            game_in_progress = true;
            savefile = "";
        }

        break;
    }
    case IDM_FILE_OPEN: {
        if (game_in_progress || movie_in_progress) {
            plog(_("プレイ中はゲームをロードすることができません！", "You can't open a new game while you're still playing!"));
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
                game_in_progress = true;
            }
        }

        break;
    }
    case IDM_FILE_SAVE: {
        if (game_in_progress && AngbandWorld::get_instance().character_generated) {
            if (!can_save) {
                plog(_("今はセーブすることは出来ません。", "You may not do that right now."));
                break;
            }

            msg_flag = false;
            do_cmd_save_game(player_ptr, false);
        } else {
            plog(_("今、セーブすることは出来ません。", "You may not do that right now."));
        }

        break;
    }
    case IDM_FILE_EXIT: {
        if (game_in_progress && AngbandWorld::get_instance().character_generated) {
            if (!can_save) {
                plog(_("今は終了できません。", "You may not do that right now."));
                break;
            }

            msg_flag = false;
            auto &floor = *player_ptr->current_floor_ptr;
            floor.forget_lite();
            floor.forget_view();
            floor.forget_mon_lite();

            term_key_push(SPECIAL_KEY_QUIT);
            break;
        }

        quit("");
        break;
    }
    case IDM_FILE_SCORE: {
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
    case IDM_FILE_MOVIE: {
        if (game_in_progress || movie_in_progress) {
            plog(_("プレイ中はムービーをロードすることができません！", "You can't open a movie while you're playing!"));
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
                movie_in_progress = true;
            }
        }

        break;
    }
    case IDM_WINDOW_VIS_0: {
        plog(_("メインウィンドウは非表示にできません！", "You are not allowed to do that!"));
        break;
    }
    case IDM_WINDOW_VIS_1:
    case IDM_WINDOW_VIS_2:
    case IDM_WINDOW_VIS_3:
    case IDM_WINDOW_VIS_4:
    case IDM_WINDOW_VIS_5:
    case IDM_WINDOW_VIS_6:
    case IDM_WINDOW_VIS_7: {
        int i = wCmd - IDM_WINDOW_VIS_0;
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
    case IDM_WINDOW_FONT_0:
    case IDM_WINDOW_FONT_1:
    case IDM_WINDOW_FONT_2:
    case IDM_WINDOW_FONT_3:
    case IDM_WINDOW_FONT_4:
    case IDM_WINDOW_FONT_5:
    case IDM_WINDOW_FONT_6:
    case IDM_WINDOW_FONT_7: {
        int i = wCmd - IDM_WINDOW_FONT_0;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        term_change_font(td);
        break;
    }
    case IDM_WINDOW_POS_1:
    case IDM_WINDOW_POS_2:
    case IDM_WINDOW_POS_3:
    case IDM_WINDOW_POS_4:
    case IDM_WINDOW_POS_5:
    case IDM_WINDOW_POS_6:
    case IDM_WINDOW_POS_7: {
        int i = wCmd - IDM_WINDOW_POS_0;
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
    case IDM_WINDOW_I_WID_0:
    case IDM_WINDOW_I_WID_1:
    case IDM_WINDOW_I_WID_2:
    case IDM_WINDOW_I_WID_3:
    case IDM_WINDOW_I_WID_4:
    case IDM_WINDOW_I_WID_5:
    case IDM_WINDOW_I_WID_6:
    case IDM_WINDOW_I_WID_7: {
        int i = wCmd - IDM_WINDOW_I_WID_0;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        td->tile_wid += 1;
        term_getsize(td);
        term_window_resize(td);
        break;
    }
    case IDM_WINDOW_D_WID_0:
    case IDM_WINDOW_D_WID_1:
    case IDM_WINDOW_D_WID_2:
    case IDM_WINDOW_D_WID_3:
    case IDM_WINDOW_D_WID_4:
    case IDM_WINDOW_D_WID_5:
    case IDM_WINDOW_D_WID_6:
    case IDM_WINDOW_D_WID_7: {
        int i = wCmd - IDM_WINDOW_D_WID_0;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        td->tile_wid -= 1;
        term_getsize(td);
        term_window_resize(td);
        break;
    }
    case IDM_WINDOW_I_HGT_0:
    case IDM_WINDOW_I_HGT_1:
    case IDM_WINDOW_I_HGT_2:
    case IDM_WINDOW_I_HGT_3:
    case IDM_WINDOW_I_HGT_4:
    case IDM_WINDOW_I_HGT_5:
    case IDM_WINDOW_I_HGT_6:
    case IDM_WINDOW_I_HGT_7: {
        int i = wCmd - IDM_WINDOW_I_HGT_0;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        td->tile_hgt += 1;
        term_getsize(td);
        term_window_resize(td);
        break;
    }
    case IDM_WINDOW_D_HGT_0:
    case IDM_WINDOW_D_HGT_1:
    case IDM_WINDOW_D_HGT_2:
    case IDM_WINDOW_D_HGT_3:
    case IDM_WINDOW_D_HGT_4:
    case IDM_WINDOW_D_HGT_5:
    case IDM_WINDOW_D_HGT_6:
    case IDM_WINDOW_D_HGT_7: {
        int i = wCmd - IDM_WINDOW_D_HGT_0;
        if ((i < 0) || (i >= MAX_TERM_DATA)) {
            break;
        }

        td = &data[i];
        td->tile_hgt -= 1;
        term_getsize(td);
        term_window_resize(td);
        break;
    }
    case IDM_WINDOW_KEEP_SUBWINDOWS: {
        keep_subwindows = !keep_subwindows;
        break;
    }
    case IDM_OPTIONS_NO_GRAPHICS: {
        if (arg_graphics != enum2i(graphics_mode::GRAPHICS_NONE)) {
            arg_graphics = enum2i(graphics_mode::GRAPHICS_NONE);
            if (game_in_progress) {
                do_cmd_redraw(player_ptr);
            }
        }
        break;
    }
    case IDM_OPTIONS_OLD_GRAPHICS: {
        if (arg_graphics != enum2i(graphics_mode::GRAPHICS_ORIGINAL)) {
            arg_graphics = enum2i(graphics_mode::GRAPHICS_ORIGINAL);
            if (game_in_progress) {
                do_cmd_redraw(player_ptr);
            }
        }

        break;
    }
    case IDM_OPTIONS_NEW_GRAPHICS: {
        if (arg_graphics != enum2i(graphics_mode::GRAPHICS_ADAM_BOLT)) {
            arg_graphics = enum2i(graphics_mode::GRAPHICS_ADAM_BOLT);
            if (game_in_progress) {
                do_cmd_redraw(player_ptr);
            }
        }

        break;
    }
    case IDM_OPTIONS_NEW2_GRAPHICS: {
        if (arg_graphics != enum2i(graphics_mode::GRAPHICS_HENGBAND)) {
            arg_graphics = enum2i(graphics_mode::GRAPHICS_HENGBAND);
            if (game_in_progress) {
                do_cmd_redraw(player_ptr);
            }
        }

        break;
    }
    case IDM_OPTIONS_ORIGINAL_TERRAIN: {
        if (arg_graphics != enum2i(graphics_mode::GRAPHICS_ORIGINAL_TERRAIN)) {
            arg_graphics = enum2i(graphics_mode::GRAPHICS_ORIGINAL_TERRAIN);
            if (game_in_progress) {
                do_cmd_redraw(player_ptr);
            }
        }
        break;
    }
    case IDM_OPTIONS_BIGTILE: {
        if (arg_graphics == enum2i(graphics_mode::GRAPHICS_ORIGINAL_TERRAIN) && original_tiles::double_map_size) {
            break;
        }
        td = &data[0];
        arg_bigtile = !arg_bigtile;
        rebuild_term(td);
        break;
    }
    case IDM_OPTIONS_DOUBLE_MAP: {
        if (arg_graphics != enum2i(graphics_mode::GRAPHICS_ORIGINAL_TERRAIN)) {
            break;
        }
        original_tiles::double_map_size = !original_tiles::double_map_size;
        if (original_tiles::double_map_size && graphic.get_mode() == graphics_mode::GRAPHICS_ORIGINAL_TERRAIN) {
            arg_bigtile = use_bigtile = true;
        }
        auto *previous = game_term;
        term_activate(&data[0].t);
        if (game_in_progress) {
            resize_map();
            do_cmd_redraw(player_ptr);
        }
        term_activate(previous);
        break;
    }
    case IDM_OPTIONS_MUSIC: {
        arg_music = !arg_music;
        use_music = arg_music;
        if (!use_music) {
            main_win_music::stop_music();
            break;
        }

        init_music();
        if (game_in_progress) {
            select_floor_music(player_ptr);
        }

        break;
    }
    case IDM_OPTIONS_MUSIC_VOLUME_100:
    case IDM_OPTIONS_MUSIC_VOLUME_090:
    case IDM_OPTIONS_MUSIC_VOLUME_080:
    case IDM_OPTIONS_MUSIC_VOLUME_070:
    case IDM_OPTIONS_MUSIC_VOLUME_060:
    case IDM_OPTIONS_MUSIC_VOLUME_050:
    case IDM_OPTIONS_MUSIC_VOLUME_040:
    case IDM_OPTIONS_MUSIC_VOLUME_030:
    case IDM_OPTIONS_MUSIC_VOLUME_020:
    case IDM_OPTIONS_MUSIC_VOLUME_010: {
        arg_music_volume_table_index = wCmd - IDM_OPTIONS_MUSIC_VOLUME_100;
        if (use_music) {
            main_win_music::set_music_volume(main_win_music::VOLUME_TABLE[arg_music_volume_table_index]);
        }
        break;
    }
    case IDM_OPTIONS_MUSIC_PAUSE_INACTIVE: {
        use_pause_music_inactive = !use_pause_music_inactive;
        break;
    }
    case IDM_OPTIONS_OPEN_MUSIC_DIR: {
        const auto path = path_build(ANGBAND_DIR_XTRA_MUSIC, "music.cfg");
        open_dir_in_explorer(path);
        break;
    }
    case IDM_OPTIONS_SOUND: {
        arg_sound = !arg_sound;
        change_sound_mode(arg_sound);
        break;
    }
    case IDM_OPTIONS_SOUND_VOLUME_100:
    case IDM_OPTIONS_SOUND_VOLUME_090:
    case IDM_OPTIONS_SOUND_VOLUME_080:
    case IDM_OPTIONS_SOUND_VOLUME_070:
    case IDM_OPTIONS_SOUND_VOLUME_060:
    case IDM_OPTIONS_SOUND_VOLUME_050:
    case IDM_OPTIONS_SOUND_VOLUME_040:
    case IDM_OPTIONS_SOUND_VOLUME_030:
    case IDM_OPTIONS_SOUND_VOLUME_020:
    case IDM_OPTIONS_SOUND_VOLUME_010: {
        arg_sound_volume_table_index = wCmd - IDM_OPTIONS_SOUND_VOLUME_100;
        break;
    }
    case IDM_OPTIONS_OPEN_SOUND_DIR: {
        const auto path = path_build(ANGBAND_DIR_XTRA_SOUND, "sound.cfg");
        open_dir_in_explorer(path);
        break;
    }
    case IDM_OPTIONS_NO_BG: {
        change_bg_mode(bg_mode::BG_NONE);
        break;
    }
    case IDM_OPTIONS_PRESET_BG: {
        change_bg_mode(bg_mode::BG_PRESET);
        break;
    }
    case IDM_OPTIONS_BG: {
        if (change_bg_mode(bg_mode::BG_ONE)) {
            break;
        }
        // 壁紙の設定に失敗した（ファイルが存在しない等）場合、壁紙に使うファイルを選択させる
    }
        [[fallthrough]];
    case IDM_OPTIONS_OPEN_BG: {
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = data[0].w;
        ofn.lpstrFilter = L"Image Files (*.bmp;*.png;*.jpg;*.jpeg;)\0*.bmp;*.png;*.jpg;*.jpeg;\0";
        ofn.nFilterIndex = 1;
        ofn.lpstrTitle = _(L"壁紙を選んでね。", L"Choose wall paper.");
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
        const auto &filename = get_open_filename(&ofn, "", wallpaper_path, MAIN_WIN_MAX_PATH);
        if (filename) {
            wallpaper_path = *filename;
            change_bg_mode(bg_mode::BG_ONE, true, true);
        }
        break;
    }
    case IDM_DUMP_SCREEN_HTML: {
        save_screen_as_html(data[0].w);
        break;
    }
    }
}
