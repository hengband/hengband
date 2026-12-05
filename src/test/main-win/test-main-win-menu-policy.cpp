/*!
 * @brief メニュー項目の表示と、コマンドを実行してよいかのテスト
 * @details ダイアログやウィンドウは使わない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "locale/language-switcher.h"
#include "main-win/graphics-mode.h"
#include "main-win/main-win-menu-policy.h"
#include "util/enum-converter.h"

#include <doctest/doctest.h>

#include <string>

namespace {

void check_command(int command_id, MenuCommandKind kind, int index, int width_delta, int height_delta)
{
    const auto command = MenuCommand::from_id(command_id);
    CHECK_EQ(static_cast<int>(command.kind), static_cast<int>(kind));
    CHECK_EQ(command.index, index);
    CHECK_EQ(command.tile_width_delta, width_delta);
    CHECK_EQ(command.tile_height_delta, height_delta);
}

MenuSnapshot session_of(bool game, bool movie, bool generated, bool saveable)
{
    MenuSnapshot snapshot;
    snapshot.game_in_progress = game;
    snapshot.movie_in_progress = movie;
    snapshot.character_generated = generated;
    snapshot.can_save = saveable;
    return snapshot;
}

}

TEST_CASE("Menu refusal messages keep the two save wordings apart")
{
    const auto playing = session_of(true, false, false, false);
    CHECK_EQ(std::string(playing.file_new().message()), std::string(_("プレイ中は新しいゲームを始めることができません！", "You can't start a new game while you're still playing!")));
    CHECK_EQ(std::string(playing.file_open().message()), std::string(_("プレイ中はゲームをロードすることができません！", "You can't open a new game while you're still playing!")));
    CHECK_EQ(std::string(playing.file_movie().message()), std::string(_("プレイ中はムービーをロードすることができません！", "You can't open a movie while you're playing!")));
    CHECK_EQ(std::string(session_of(false, false, false, false).file_new().message()), "");

    CHECK_EQ(std::string(MenuSaveDecision{ MenuSavePath::RefuseNow }.message()), std::string(_("今はセーブすることは出来ません。", "You may not do that right now.")));
    CHECK_EQ(std::string(MenuSaveDecision{ MenuSavePath::RefuseIdle }.message()), std::string(_("今、セーブすることは出来ません。", "You may not do that right now.")));
    CHECK_EQ(std::string(MenuSaveDecision{ MenuSavePath::Save }.message()), "");
    CHECK_EQ(std::string(MenuExitDecision{ MenuExitPath::RefuseNow }.message()), std::string(_("今は終了できません。", "You may not do that right now.")));
    CHECK_EQ(std::string(MenuExitDecision{ MenuExitPath::LeaveGame }.message()), "");
    CHECK_EQ(std::string(MenuCommand::from_id(IDM_WINDOW_VIS_0).message()), std::string(_("メインウィンドウは非表示にできません！", "You are not allowed to do that!")));
    CHECK_EQ(std::string(MenuCommand::from_id(IDM_FILE_NEW).message()), "");
}

TEST_CASE("Menu appearance follows character generation")
{
    MenuSnapshot snapshot;
    auto appearance = snapshot.appearance();
    CHECK_UNARY(appearance.file_new_enabled);
    CHECK_UNARY(appearance.file_open_enabled);
    CHECK_UNARY_FALSE(appearance.file_save_enabled);

    snapshot.character_generated = true;
    appearance = snapshot.appearance();
    CHECK_UNARY_FALSE(appearance.file_new_enabled);
    CHECK_UNARY_FALSE(appearance.file_open_enabled);
    CHECK_UNARY(appearance.file_save_enabled);
}

TEST_CASE("Menu appearance enables font and size only for a visible terminal")
{
    MenuSnapshot snapshot;
    snapshot.terms[0].visible = true;
    snapshot.terms[0].position_fixed = true;
    snapshot.terms[3].visible = false;
    snapshot.terms[3].position_fixed = true;
    snapshot.keep_subwindows = true;
    const auto appearance = snapshot.appearance();

    CHECK_UNARY(appearance.terms[0].visible_checked);
    CHECK_UNARY(appearance.terms[0].font_enabled);
    CHECK_UNARY(appearance.terms[0].position_checked);
    CHECK_UNARY(appearance.terms[0].position_enabled);
    CHECK_UNARY(appearance.terms[0].increase_width_enabled);
    CHECK_UNARY(appearance.terms[0].decrease_height_enabled);

    CHECK_UNARY_FALSE(appearance.terms[3].visible_checked);
    CHECK_UNARY_FALSE(appearance.terms[3].font_enabled);
    CHECK_UNARY(appearance.terms[3].position_checked);
    CHECK_UNARY_FALSE(appearance.terms[3].position_enabled);
    CHECK_UNARY_FALSE(appearance.terms[3].increase_width_enabled);
    CHECK_UNARY_FALSE(appearance.terms[3].decrease_width_enabled);
    CHECK_UNARY_FALSE(appearance.terms[3].increase_height_enabled);
    CHECK_UNARY_FALSE(appearance.terms[3].decrease_height_enabled);
    CHECK_UNARY(appearance.keep_subwindows_checked);
}

TEST_CASE("Menu appearance checks one graphics mode and locks big tiles on a doubled original map")
{
    const GraphicsMode modes[] = {
        GraphicsMode::NONE,
        GraphicsMode::ORIGINAL,
        GraphicsMode::ADAM_BOLT,
        GraphicsMode::HENGBAND,
        GraphicsMode::ORIGINAL_TERRAIN,
    };
    for (const auto mode : modes) {
        MenuSnapshot snapshot;
        snapshot.graphics_mode = mode;
        snapshot.big_tile = true;
        const auto appearance = snapshot.appearance();
        CHECK_EQ(appearance.graphics_none_checked, mode == GraphicsMode::NONE);
        CHECK_EQ(appearance.graphics_original_checked, mode == GraphicsMode::ORIGINAL);
        CHECK_EQ(appearance.graphics_adam_bolt_checked, mode == GraphicsMode::ADAM_BOLT);
        CHECK_EQ(appearance.graphics_hengband_checked, mode == GraphicsMode::HENGBAND);
        CHECK_EQ(appearance.graphics_original_terrain_checked, mode == GraphicsMode::ORIGINAL_TERRAIN);
        CHECK_UNARY_FALSE(appearance.double_map_checked);
        CHECK_EQ(appearance.double_map_enabled, mode == GraphicsMode::ORIGINAL_TERRAIN);
        CHECK_UNARY(appearance.big_tile_checked);
        CHECK_UNARY(appearance.big_tile_enabled);
    }

    MenuSnapshot doubled;
    doubled.graphics_mode = GraphicsMode::ORIGINAL_TERRAIN;
    doubled.original_terrain_double_size = true;
    doubled.big_tile = true;
    const auto locked = doubled.appearance();
    CHECK_UNARY(locked.double_map_checked);
    CHECK_UNARY(locked.double_map_enabled);
    CHECK_UNARY(locked.big_tile_checked);
    CHECK_UNARY_FALSE(locked.big_tile_enabled);
}

TEST_CASE("Menu appearance checks the background mode")
{
    const int modes[] = { MENU_BACKGROUND_NONE, MENU_BACKGROUND_ONE, MENU_BACKGROUND_PRESET };
    for (const auto mode : modes) {
        MenuSnapshot snapshot;
        snapshot.background_mode = mode;
        snapshot.music = true;
        snapshot.music_volume_index = 4;
        snapshot.pause_music_when_inactive = true;
        snapshot.sound = true;
        snapshot.sound_volume_index = 9;
        const auto appearance = snapshot.appearance();
        CHECK_EQ(appearance.background_none_checked, mode == MENU_BACKGROUND_NONE);
        CHECK_EQ(appearance.background_one_checked, mode == MENU_BACKGROUND_ONE);
        CHECK_EQ(appearance.background_preset_checked, mode == MENU_BACKGROUND_PRESET);
        CHECK_UNARY(appearance.music_checked);
        CHECK_EQ(appearance.music_volume_index, 4);
        CHECK_UNARY(appearance.pause_music_checked);
        CHECK_UNARY(appearance.sound_checked);
        CHECK_EQ(appearance.sound_volume_index, 9);
    }
}

TEST_CASE("Menu commands classify window ids and leave the missing position zero alone")
{
    check_command(IDM_WINDOW_VIS_0, MenuCommandKind::HideMainWindow, 0, 0, 0);
    check_command(IDM_WINDOW_VIS_1, MenuCommandKind::ToggleWindowVisible, 1, 0, 0);
    check_command(IDM_WINDOW_VIS_7, MenuCommandKind::ToggleWindowVisible, 7, 0, 0);
    check_command(IDM_WINDOW_VIS_7 + 1, MenuCommandKind::None, 0, 0, 0);
    check_command(IDM_WINDOW_FONT_0, MenuCommandKind::ChangeFont, 0, 0, 0);
    check_command(IDM_WINDOW_FONT_7, MenuCommandKind::ChangeFont, 7, 0, 0);
    check_command(IDM_WINDOW_POS_0, MenuCommandKind::None, 0, 0, 0);
    check_command(IDM_WINDOW_POS_1, MenuCommandKind::ToggleWindowPosition, 1, 0, 0);
    check_command(IDM_WINDOW_POS_7, MenuCommandKind::ToggleWindowPosition, 7, 0, 0);
    check_command(IDM_WINDOW_I_WID_0, MenuCommandKind::ChangeTileSize, 0, 1, 0);
    check_command(IDM_WINDOW_I_WID_7, MenuCommandKind::ChangeTileSize, 7, 1, 0);
    check_command(IDM_WINDOW_D_WID_0, MenuCommandKind::ChangeTileSize, 0, -1, 0);
    check_command(IDM_WINDOW_D_WID_7, MenuCommandKind::ChangeTileSize, 7, -1, 0);
    check_command(IDM_WINDOW_I_HGT_0, MenuCommandKind::ChangeTileSize, 0, 0, 1);
    check_command(IDM_WINDOW_I_HGT_7, MenuCommandKind::ChangeTileSize, 7, 0, 1);
    check_command(IDM_WINDOW_D_HGT_0, MenuCommandKind::ChangeTileSize, 0, 0, -1);
    check_command(IDM_WINDOW_D_HGT_7, MenuCommandKind::ChangeTileSize, 7, 0, -1);
    check_command(IDM_WINDOW_I_WID_7 + 1, MenuCommandKind::None, 0, 0, 0);
    check_command(IDM_WINDOW_KEEP_SUBWINDOWS, MenuCommandKind::ToggleKeepSubwindows, 0, 0, 0);
}

TEST_CASE("Menu commands classify options, volumes, and unknown ids")
{
    check_command(IDM_FILE_NEW, MenuCommandKind::FileNew, 0, 0, 0);
    check_command(IDM_FILE_OPEN, MenuCommandKind::FileOpen, 0, 0, 0);
    check_command(IDM_FILE_SAVE, MenuCommandKind::FileSave, 0, 0, 0);
    check_command(IDM_FILE_EXIT, MenuCommandKind::FileExit, 0, 0, 0);
    check_command(IDM_FILE_SCORE, MenuCommandKind::FileScore, 0, 0, 0);
    check_command(IDM_FILE_MOVIE, MenuCommandKind::FileMovie, 0, 0, 0);
    check_command(IDM_OPTIONS_NO_GRAPHICS, MenuCommandKind::SetGraphics, enum2i(GraphicsMode::NONE), 0, 0);
    check_command(IDM_OPTIONS_OLD_GRAPHICS, MenuCommandKind::SetGraphics, enum2i(GraphicsMode::ORIGINAL), 0, 0);
    check_command(IDM_OPTIONS_NEW_GRAPHICS, MenuCommandKind::SetGraphics, enum2i(GraphicsMode::ADAM_BOLT), 0, 0);
    check_command(IDM_OPTIONS_NEW2_GRAPHICS, MenuCommandKind::SetGraphics, enum2i(GraphicsMode::HENGBAND), 0, 0);
    check_command(IDM_OPTIONS_ORIGINAL_TERRAIN, MenuCommandKind::SetGraphics, enum2i(GraphicsMode::ORIGINAL_TERRAIN), 0, 0);
    check_command(IDM_OPTIONS_BIGTILE, MenuCommandKind::ToggleBigTile, 0, 0, 0);
    check_command(IDM_OPTIONS_DOUBLE_MAP, MenuCommandKind::ToggleDoubleMap, 0, 0, 0);
    check_command(IDM_OPTIONS_MUSIC, MenuCommandKind::ToggleMusic, 0, 0, 0);
    check_command(IDM_OPTIONS_MUSIC_VOLUME_100, MenuCommandKind::SetMusicVolume, 0, 0, 0);
    check_command(IDM_OPTIONS_MUSIC_VOLUME_010, MenuCommandKind::SetMusicVolume, 9, 0, 0);
    check_command(IDM_OPTIONS_MUSIC_VOLUME_100 - 1, MenuCommandKind::None, 0, 0, 0);
    check_command(IDM_OPTIONS_MUSIC_PAUSE_INACTIVE, MenuCommandKind::TogglePauseMusic, 0, 0, 0);
    check_command(IDM_OPTIONS_OPEN_MUSIC_DIR, MenuCommandKind::OpenMusicDir, 0, 0, 0);
    check_command(IDM_OPTIONS_SOUND, MenuCommandKind::ToggleSound, 0, 0, 0);
    check_command(IDM_OPTIONS_SOUND_VOLUME_100, MenuCommandKind::SetSoundVolume, 0, 0, 0);
    check_command(IDM_OPTIONS_SOUND_VOLUME_010, MenuCommandKind::SetSoundVolume, 9, 0, 0);
    check_command(IDM_OPTIONS_SOUND_VOLUME_010 + 1, MenuCommandKind::None, 0, 0, 0);
    check_command(IDM_OPTIONS_OPEN_SOUND_DIR, MenuCommandKind::OpenSoundDir, 0, 0, 0);
    check_command(IDM_OPTIONS_NO_BG, MenuCommandKind::SetBackgroundNone, 0, 0, 0);
    check_command(IDM_OPTIONS_BG, MenuCommandKind::SetBackgroundOne, 0, 0, 0);
    check_command(IDM_OPTIONS_PRESET_BG, MenuCommandKind::SetBackgroundPreset, 0, 0, 0);
    check_command(IDM_OPTIONS_OPEN_BG, MenuCommandKind::OpenBackground, 0, 0, 0);
    check_command(IDM_DUMP_SCREEN_HTML, MenuCommandKind::DumpScreenHtml, 0, 0, 0);
    check_command(999, MenuCommandKind::None, 0, 0, 0);
}

TEST_CASE("Menu file commands stay closed while a game or a movie is in progress")
{
    CHECK_EQ(static_cast<int>(session_of(false, false, false, false).file_new().action), static_cast<int>(MenuFileNew::Start));
    CHECK_EQ(static_cast<int>(session_of(true, false, false, false).file_new().action), static_cast<int>(MenuFileNew::Busy));
    CHECK_EQ(static_cast<int>(session_of(false, true, false, false).file_new().action), static_cast<int>(MenuFileNew::Busy));
    CHECK_EQ(static_cast<int>(session_of(false, false, false, false).file_open().action), static_cast<int>(MenuFileOpen::Browse));
    CHECK_EQ(static_cast<int>(session_of(true, false, false, false).file_open().action), static_cast<int>(MenuFileOpen::Busy));
    CHECK_EQ(static_cast<int>(session_of(false, false, false, false).file_movie().action), static_cast<int>(MenuFileMovie::Browse));
    CHECK_EQ(static_cast<int>(session_of(false, true, false, false).file_movie().action), static_cast<int>(MenuFileMovie::Busy));
}

TEST_CASE("Menu save and exit refuse a generated game that cannot save")
{
    CHECK_EQ(static_cast<int>(session_of(false, false, false, true).save_choice().path), static_cast<int>(MenuSavePath::RefuseIdle));
    CHECK_EQ(static_cast<int>(session_of(true, false, false, true).save_choice().path), static_cast<int>(MenuSavePath::RefuseIdle));
    CHECK_EQ(static_cast<int>(session_of(false, false, true, true).save_choice().path), static_cast<int>(MenuSavePath::RefuseIdle));
    CHECK_EQ(static_cast<int>(session_of(true, false, true, false).save_choice().path), static_cast<int>(MenuSavePath::RefuseNow));
    CHECK_EQ(static_cast<int>(session_of(true, false, true, true).save_choice().path), static_cast<int>(MenuSavePath::Save));

    CHECK_EQ(static_cast<int>(session_of(false, false, false, false).exit_choice().path), static_cast<int>(MenuExitPath::QuitProcess));
    CHECK_EQ(static_cast<int>(session_of(true, false, false, true).exit_choice().path), static_cast<int>(MenuExitPath::QuitProcess));
    CHECK_EQ(static_cast<int>(session_of(true, false, true, false).exit_choice().path), static_cast<int>(MenuExitPath::RefuseNow));
    CHECK_EQ(static_cast<int>(session_of(true, false, true, true).exit_choice().path), static_cast<int>(MenuExitPath::LeaveGame));
}

TEST_CASE("Menu graphics guards keep the original terrain lock")
{
    MenuSnapshot doubled_terrain;
    doubled_terrain.graphics_mode = GraphicsMode::ORIGINAL_TERRAIN;
    doubled_terrain.original_terrain_double_size = true;
    CHECK_UNARY_FALSE(doubled_terrain.allows_bigtile_toggle());

    MenuSnapshot terrain;
    terrain.graphics_mode = GraphicsMode::ORIGINAL_TERRAIN;
    CHECK_UNARY(terrain.allows_bigtile_toggle());
    CHECK_UNARY(terrain.allows_double_map_toggle());

    MenuSnapshot none;
    none.graphics_mode = GraphicsMode::NONE;
    none.original_terrain_double_size = true;
    CHECK_UNARY(none.allows_bigtile_toggle());
    CHECK_UNARY_FALSE(none.allows_double_map_toggle());

    MenuSnapshot original;
    original.graphics_mode = GraphicsMode::ORIGINAL;
    CHECK_UNARY_FALSE(original.allows_double_map_toggle());

    MenuSnapshot hengband;
    hengband.graphics_mode = GraphicsMode::HENGBAND;
    CHECK_UNARY_FALSE(hengband.changes_graphics_to(GraphicsMode::HENGBAND));
    CHECK_UNARY(none.changes_graphics_to(GraphicsMode::ORIGINAL));
}

#endif
