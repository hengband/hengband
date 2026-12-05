/*!
 * @file main-win-menu-policy.cpp
 * @brief メニュー項目の表示と、コマンドを実行してよいか
 */

#include "main-win/main-win-menu-policy.h"
#include "locale/language-switcher.h"
#include "main-win/graphics-mode.h"
#include "util/enum-converter.h"

namespace {

MenuCommand command_in_range(int command_id, int first, int last, MenuCommandKind kind)
{
    if (command_id < first || command_id > last) {
        return {};
    }

    MenuCommand command;
    command.kind = kind;
    command.index = command_id - first;
    return command;
}

MenuCommand tile_size_command(int command_id, int first, int last, int width_delta, int height_delta)
{
    auto command = command_in_range(command_id, first, last, MenuCommandKind::ChangeTileSize);
    command.tile_width_delta = width_delta;
    command.tile_height_delta = height_delta;
    if (command.kind == MenuCommandKind::None) {
        command.tile_width_delta = 0;
        command.tile_height_delta = 0;
    }
    return command;
}

}

/*!
 * @brief このターミナルの項目の、有効とチェックを決める
 * @return 表示中ならフォントや寸法も有効。位置のチェックは固定中かで決まる
 */
MenuTermAppearance MenuTermState::appearance() const
{
    MenuTermAppearance result;
    result.visible_checked = this->visible;
    result.font_enabled = this->visible;
    result.position_checked = this->position_fixed;
    result.position_enabled = this->visible;
    result.increase_width_enabled = this->visible;
    result.decrease_width_enabled = this->visible;
    result.increase_height_enabled = this->visible;
    result.decrease_height_enabled = this->visible;
    return result;
}

/*!
 * @brief ゲームかムービーの最中か
 * @return 新しいゲームやファイルを開けないとき true
 */
bool MenuSnapshot::session_busy() const
{
    return this->game_in_progress || this->movie_in_progress;
}

/*!
 * @brief 作成済みのキャラクターでプレイ中か
 * @return セーブや終了の対象になるとき true
 */
bool MenuSnapshot::generated_game() const
{
    return this->game_in_progress && this->character_generated;
}

/*!
 * @brief メニューを開いたあとの項目の状態を決める
 * @return 有効とチェック。プリセット壁紙の無効化はここには含めない
 */
MenuAppearance MenuSnapshot::appearance() const
{
    MenuAppearance result;
    result.file_new_enabled = !this->character_generated;
    result.file_open_enabled = !this->character_generated;
    result.file_save_enabled = this->character_generated;
    for (int i = 0; i < MAX_TERM_DATA; ++i) {
        result.terms[i] = this->terms[i].appearance();
    }

    result.keep_subwindows_checked = this->keep_subwindows;
    result.graphics_none_checked = this->graphics_mode == GraphicsMode::NONE;
    result.graphics_original_checked = this->graphics_mode == GraphicsMode::ORIGINAL;
    result.graphics_adam_bolt_checked = this->graphics_mode == GraphicsMode::ADAM_BOLT;
    result.graphics_hengband_checked = this->graphics_mode == GraphicsMode::HENGBAND;
    result.graphics_original_terrain_checked = this->graphics_mode == GraphicsMode::ORIGINAL_TERRAIN;
    const auto original_terrain = this->graphics_mode == GraphicsMode::ORIGINAL_TERRAIN;
    result.double_map_checked = original_terrain && this->original_terrain_double_size;
    result.double_map_enabled = original_terrain;
    result.big_tile_checked = this->big_tile;
    result.big_tile_enabled = !(original_terrain && this->original_terrain_double_size);
    result.music_checked = this->music;
    result.music_volume_index = this->music_volume_index;
    result.pause_music_checked = this->pause_music_when_inactive;
    result.sound_checked = this->sound;
    result.sound_volume_index = this->sound_volume_index;
    result.background_none_checked = this->background_mode == MENU_BACKGROUND_NONE;
    result.background_one_checked = this->background_mode == MENU_BACKGROUND_ONE;
    result.background_preset_checked = this->background_mode == MENU_BACKGROUND_PRESET;
    return result;
}

/*!
 * @brief 新しいゲームを始めてよいかを決める
 * @return プレイ中は Busy。それ以外は Start
 */
MenuFileNewDecision MenuSnapshot::file_new() const
{
    MenuFileNewDecision decision;
    decision.action = session_busy() ? MenuFileNew::Busy : MenuFileNew::Start;
    return decision;
}

/*!
 * @brief セーブファイルを開くダイアログへ進んでよいかを決める
 * @return プレイ中は Busy。それ以外は Browse
 */
MenuFileOpenDecision MenuSnapshot::file_open() const
{
    MenuFileOpenDecision decision;
    decision.action = session_busy() ? MenuFileOpen::Busy : MenuFileOpen::Browse;
    return decision;
}

/*!
 * @brief ムービーを開くダイアログへ進んでよいかを決める
 * @return プレイ中は Busy。それ以外は Browse
 */
MenuFileMovieDecision MenuSnapshot::file_movie() const
{
    MenuFileMovieDecision decision;
    decision.action = session_busy() ? MenuFileMovie::Busy : MenuFileMovie::Browse;
    return decision;
}

/*!
 * @brief セーブしてよいかを決める
 * @return 作成済みのゲームでだけ Save。セーブできないときは RefuseNow
 */
MenuSaveDecision MenuSnapshot::save_choice() const
{
    MenuSaveDecision decision;
    if (!generated_game()) {
        decision.path = MenuSavePath::RefuseIdle;
    } else if (!this->can_save) {
        decision.path = MenuSavePath::RefuseNow;
    } else {
        decision.path = MenuSavePath::Save;
    }
    return decision;
}

/*!
 * @brief 終了のしかたを決める
 * @return 作成済みのゲームは離脱か拒否。それ以外はプロセスを終える
 */
MenuExitDecision MenuSnapshot::exit_choice() const
{
    MenuExitDecision decision;
    if (!generated_game()) {
        decision.path = MenuExitPath::QuitProcess;
    } else if (!this->can_save) {
        decision.path = MenuExitPath::RefuseNow;
    } else {
        decision.path = MenuExitPath::LeaveGame;
    }
    return decision;
}

/*!
 * @brief ビッグタイルの切り替えを受け付けるか
 * @return 拡大中の Original 地形では切り替えない
 */
bool MenuSnapshot::allows_bigtile_toggle() const
{
    return !(this->graphics_mode == GraphicsMode::ORIGINAL_TERRAIN && this->original_terrain_double_size);
}

/*!
 * @brief マップ拡大の切り替えを受け付けるか
 * @return Original 地形のときだけ受け付ける
 */
bool MenuSnapshot::allows_double_map_toggle() const
{
    return this->graphics_mode == GraphicsMode::ORIGINAL_TERRAIN;
}

/*!
 * @brief グラフィクスモードの指定が、現在のモードと違うか
 * @param requested_mode メニューが指定したモード
 * @return 同じモードの再指定では再描画しない
 */
bool MenuSnapshot::changes_graphics_to(const GraphicsMode requested_mode) const
{
    return this->graphics_mode != requested_mode;
}

/*!
 * @brief プレイ中に新しいゲームを拒む文言
 * @return Busy のときだけ表示する文言。始められるときは空文字
 */
const char *MenuFileNewDecision::message() const
{
    if (this->action == MenuFileNew::Busy) {
        return _("プレイ中は新しいゲームを始めることができません！", "You can't start a new game while you're still playing!");
    }
    return "";
}

/*!
 * @brief プレイ中にセーブファイルを開くことを拒む文言
 * @return Busy のときだけ表示する文言。開けるときは空文字
 */
const char *MenuFileOpenDecision::message() const
{
    if (this->action == MenuFileOpen::Busy) {
        return _("プレイ中はゲームをロードすることができません！", "You can't open a new game while you're still playing!");
    }
    return "";
}

/*!
 * @brief プレイ中にムービーを開くことを拒む文言
 * @return Busy のときだけ表示する文言。開けるときは空文字
 */
const char *MenuFileMovieDecision::message() const
{
    if (this->action == MenuFileMovie::Busy) {
        return _("プレイ中はムービーをロードすることができません！", "You can't open a movie while you're playing!");
    }
    return "";
}

/*!
 * @brief セーブを拒む文言
 * @return Save のときは空文字。経路によって日本語の文言が違う
 */
const char *MenuSaveDecision::message() const
{
    if (this->path == MenuSavePath::RefuseNow) {
        return _("今はセーブすることは出来ません。", "You may not do that right now.");
    }
    if (this->path == MenuSavePath::RefuseIdle) {
        return _("今、セーブすることは出来ません。", "You may not do that right now.");
    }
    return "";
}

/*!
 * @brief 終了を拒む文言
 * @return RefuseNow のときだけ表示する文言
 */
const char *MenuExitDecision::message() const
{
    if (this->path == MenuExitPath::RefuseNow) {
        return _("今は終了できません。", "You may not do that right now.");
    }
    return "";
}

/*!
 * @brief メニュー ID を、実行する処理と添字に分ける
 * @param command_id メニューのコマンド ID
 * @return 対応が無い ID は kind が None。位置固定の 0 番はメニューに無いので None
 * @details ウィンドウ操作の添字は ID の並びから求める。範囲外の ID は実行しない。
 */
MenuCommand MenuCommand::from_id(int command_id)
{
    switch (command_id) {
    case IDM_FILE_NEW:
        return { MenuCommandKind::FileNew };
    case IDM_FILE_OPEN:
        return { MenuCommandKind::FileOpen };
    case IDM_FILE_SAVE:
        return { MenuCommandKind::FileSave };
    case IDM_FILE_EXIT:
        return { MenuCommandKind::FileExit };
    case IDM_FILE_SCORE:
        return { MenuCommandKind::FileScore };
    case IDM_FILE_MOVIE:
        return { MenuCommandKind::FileMovie };
    case IDM_WINDOW_VIS_0:
        return { MenuCommandKind::HideMainWindow };
    case IDM_WINDOW_KEEP_SUBWINDOWS:
        return { MenuCommandKind::ToggleKeepSubwindows };
    case IDM_OPTIONS_NO_GRAPHICS:
        return { MenuCommandKind::SetGraphics, enum2i(GraphicsMode::NONE) };
    case IDM_OPTIONS_OLD_GRAPHICS:
        return { MenuCommandKind::SetGraphics, enum2i(GraphicsMode::ORIGINAL) };
    case IDM_OPTIONS_NEW_GRAPHICS:
        return { MenuCommandKind::SetGraphics, enum2i(GraphicsMode::ADAM_BOLT) };
    case IDM_OPTIONS_NEW2_GRAPHICS:
        return { MenuCommandKind::SetGraphics, enum2i(GraphicsMode::HENGBAND) };
    case IDM_OPTIONS_ORIGINAL_TERRAIN:
        return { MenuCommandKind::SetGraphics, enum2i(GraphicsMode::ORIGINAL_TERRAIN) };
    case IDM_OPTIONS_BIGTILE:
        return { MenuCommandKind::ToggleBigTile };
    case IDM_OPTIONS_DOUBLE_MAP:
        return { MenuCommandKind::ToggleDoubleMap };
    case IDM_OPTIONS_MUSIC:
        return { MenuCommandKind::ToggleMusic };
    case IDM_OPTIONS_MUSIC_PAUSE_INACTIVE:
        return { MenuCommandKind::TogglePauseMusic };
    case IDM_OPTIONS_OPEN_MUSIC_DIR:
        return { MenuCommandKind::OpenMusicDir };
    case IDM_OPTIONS_SOUND:
        return { MenuCommandKind::ToggleSound };
    case IDM_OPTIONS_OPEN_SOUND_DIR:
        return { MenuCommandKind::OpenSoundDir };
    case IDM_OPTIONS_NO_BG:
        return { MenuCommandKind::SetBackgroundNone };
    case IDM_OPTIONS_PRESET_BG:
        return { MenuCommandKind::SetBackgroundPreset };
    case IDM_OPTIONS_BG:
        return { MenuCommandKind::SetBackgroundOne };
    case IDM_OPTIONS_OPEN_BG:
        return { MenuCommandKind::OpenBackground };
    case IDM_DUMP_SCREEN_HTML:
        return { MenuCommandKind::DumpScreenHtml };
    default:
        break;
    }

    if (auto visible = command_in_range(command_id, IDM_WINDOW_VIS_1, IDM_WINDOW_VIS_7, MenuCommandKind::ToggleWindowVisible); visible.kind != MenuCommandKind::None) {
        visible.index += IDM_WINDOW_VIS_1 - IDM_WINDOW_VIS_0;
        return visible;
    }
    if (const auto font = command_in_range(command_id, IDM_WINDOW_FONT_0, IDM_WINDOW_FONT_7, MenuCommandKind::ChangeFont); font.kind != MenuCommandKind::None) {
        return font;
    }
    if (auto position = command_in_range(command_id, IDM_WINDOW_POS_1, IDM_WINDOW_POS_7, MenuCommandKind::ToggleWindowPosition); position.kind != MenuCommandKind::None) {
        position.index += IDM_WINDOW_POS_1 - IDM_WINDOW_POS_0;
        return position;
    }
    if (const auto widen = tile_size_command(command_id, IDM_WINDOW_I_WID_0, IDM_WINDOW_I_WID_7, 1, 0); widen.kind != MenuCommandKind::None) {
        return widen;
    }
    if (const auto narrow = tile_size_command(command_id, IDM_WINDOW_D_WID_0, IDM_WINDOW_D_WID_7, -1, 0); narrow.kind != MenuCommandKind::None) {
        return narrow;
    }
    if (const auto heighten = tile_size_command(command_id, IDM_WINDOW_I_HGT_0, IDM_WINDOW_I_HGT_7, 0, 1); heighten.kind != MenuCommandKind::None) {
        return heighten;
    }
    if (const auto shorten = tile_size_command(command_id, IDM_WINDOW_D_HGT_0, IDM_WINDOW_D_HGT_7, 0, -1); shorten.kind != MenuCommandKind::None) {
        return shorten;
    }
    if (const auto music = command_in_range(command_id, IDM_OPTIONS_MUSIC_VOLUME_100, IDM_OPTIONS_MUSIC_VOLUME_010, MenuCommandKind::SetMusicVolume); music.kind != MenuCommandKind::None) {
        return music;
    }
    if (const auto sound = command_in_range(command_id, IDM_OPTIONS_SOUND_VOLUME_100, IDM_OPTIONS_SOUND_VOLUME_010, MenuCommandKind::SetSoundVolume); sound.kind != MenuCommandKind::None) {
        return sound;
    }
    return {};
}

/*!
 * @brief このコマンドだけで決まる拒否の文言
 * @return メインウィンドウを隠すときだけ文言がある。それ以外は空文字
 */
const char *MenuCommand::message() const
{
    if (this->kind == MenuCommandKind::HideMainWindow) {
        return _("メインウィンドウは非表示にできません！", "You are not allowed to do that!");
    }
    return "";
}
