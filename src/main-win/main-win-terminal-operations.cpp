/*!
 * @file main-win-terminal-operations.cpp
 * @brief Windows の描画と入力の実装
 * @details 描画関数は大域のままにして、この型が転送するだけにする。
 */

#include "main-win/main-win-terminal-operations.h"
#include "core/visuals-reseter.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "io/screen-util.h"
#include "locale/language-switcher.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-hook.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-wndproc.h"
#include "system/h-type.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/terminal-request.h"
#include "util/enum-converter.h"
#include "view/map-tile-layout.h"
#include "world/world.h"
#define NOMINMAX
#include <windows.h>

/*!
 * @brief Windows版ユーザ設定項目実装部(実装必須) /Interact with the User
 */
static errr term_user_win(int n)
{
    (void)n;
    return 0;
}

/*!
 * @brief ゲームの色テーブルから、描画に使う色を作る
 */
void refresh_color_table()
{
    AngbandTermColors::get_instance().refresh();
}

/*!
 * @brief グラフィクスのモード変更
 * @param mode 要求されたモード。初期化に失敗したときは、戻ったモードを採用する
 */
void change_graphics_mode(const GraphicsMode mode)
{
    const auto ret = Graphics::get_instance().change_graphics(mode);
    if (ret != mode) {
        plog(_("グラフィクスを初期化できません!", "Cannot initialize graphics!"));
    }
    arg_graphics = static_cast<uint8_t>(ret);
    use_graphics = (arg_graphics > 0);
    const OriginalTerrainBigtile bigtile(ret, original_tiles::double_map_size);
    if (bigtile.forces_bigtile()) {
        arg_bigtile = use_bigtile = true;
    }
}

/*!
 * @brief React to global changes
 */
static errr term_request_win_react(PlayerType *player_ptr)
{
    refresh_color_table();

    const auto &tiles = Graphics::get_instance();
    const auto current_mode = tiles.get_mode();
    const auto was_zoomed = current_mode == GraphicsMode::ORIGINAL_TERRAIN && original_tiles::double_map_size && use_bigtile;
    const auto requested_mode = i2enum<GraphicsMode>(arg_graphics);
    if (current_mode != requested_mode) {
        change_graphics_mode(requested_mode);
        reset_visuals(player_ptr);
    }
    const auto now_zoomed = tiles.get_mode() == GraphicsMode::ORIGINAL_TERRAIN && original_tiles::double_map_size && use_bigtile;
    if (was_zoomed != now_zoomed && AngbandWorld::get_instance().character_dungeon) {
        auto *previous = game_term;
        term_activate(&data[0].t);
        resize_map();
        term_activate(previous);
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        term_data *td = &data[i];
        if ((td->cols != td->t.wid) || (td->rows != td->t.hgt)) {
            rebuild_term(td);
        }
    }

    return 0;
}

/*!
 * @brief Hack -- clear the screen
 * @details
 * Make this more efficient
 */
static errr term_request_win_clear()
{
    term_data *td = (term_data *)(game_term->data);

    RECT rc;
    GetClientRect(td->w, &rc);

    HDC hdc = td->get_hdc();
    SetBkColor(hdc, RGB(0, 0, 0));
    SelectObject(hdc, td->font_id);
    ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);

    auto &wallpaper = AngbandWallpaper::get_instance();
    if (wallpaper.get_mode() != BackgroundMode::NONE) {
        rc.left = 0;
        rc.top = 0;
        wallpaper.draw(hdc, rc);
    }

    td->refresh();
    return 0;
}

/*!
 * @brief Hack -- make a noise
 */
static errr term_request_win_noise()
{
    MessageBeep(MB_ICONASTERISK);
    return 0;
}

/*!
 * @brief Hack -- make a sound
 */
static errr term_request_win_sound(int v)
{
    if (!use_sound) {
        return 1;
    }
    return AngbandSound::get_instance().play(v, SOUND_VOLUME_TABLE[arg_sound_volume_table_index]);
}

/*!
 * @brief Hack -- play a music
 */
static bool term_request_win_music(int n, int v)
{
    if (!use_music) {
        return false;
    }

    return AngbandMusic::get_instance().play(n, v);
}

/*!
 * @brief Hack -- play a music matches a situation
 */
static bool term_request_win_scene(int v)
{
    // TODO 場面に合った壁紙変更対応
    if (!use_music) {
        return false;
    }

    AngbandMusic::get_instance().play_scene(v);
    return true;
}

/*!
 * @brief Delay for "x" milliseconds
 */
static int term_request_win_delay(int v)
{
    Sleep(v);
    return 0;
}

/*!
 * @brief Do a "special thing"
 * @todo z-termに影響があるのでPlayerTypeの追加は保留
 */
static errr term_request_win(TerminalRequest tr, int value)
{
    switch (tr) {
    case TerminalRequest::NOISE: {
        return term_request_win_noise();
    }
    case TerminalRequest::FRESH: {
        term_data *td = (term_data *)(game_term->data);
        if (td->w) {
            UpdateWindow(td->w);
        }
        return 0;
    }
    case TerminalRequest::MUSIC_BASIC:
    case TerminalRequest::MUSIC_DUNGEON:
    case TerminalRequest::MUSIC_QUEST:
    case TerminalRequest::MUSIC_TOWN:
    case TerminalRequest::MUSIC_MONSTER: {
        return term_request_win_music(enum2i(tr), value) ? 0 : 1;
    }
    case TerminalRequest::MUSIC_MUTE:
        AngbandMusic::get_instance().stop();
        return 0;
    case TerminalRequest::SCENE: {
        return term_request_win_scene(value) ? 0 : 1;
    }
    case TerminalRequest::SOUND: {
        return term_request_win_sound(value);
    }
    case TerminalRequest::BORED: {
        return term_request_win_event(0);
    }
    case TerminalRequest::EVENT: {
        return term_request_win_event(value);
    }
    case TerminalRequest::FLUSH: {
        return term_request_win_flush();
    }
    case TerminalRequest::CLEAR: {
        return term_request_win_clear();
    }
    case TerminalRequest::REACT: {
        return term_request_win_react(p_ptr);
    }
    case TerminalRequest::DELAY: {
        return term_request_win_delay(value);
    }
    // このフロントエンドでは扱わない。未対応は 1 を返す。
    case TerminalRequest::SHAPE:
    case TerminalRequest::FROSH:
    case TerminalRequest::ALIVE:
    case TerminalRequest::LEVEL:
        return 1;
    }

    return 1;
}

namespace {

/*!
 * @brief Windows の描画と入力
 */
class WindowsTerminalOperations : public TerminalFrontendNoOperation {
public:
    void perform_user_action(int code) override
    {
        term_user_win(code);
    }

    int request(TerminalRequest tr, int value) override
    {
        return term_request_win(tr, value);
    }

    void draw_cursor(int column, int row) override
    {
        term_curs_win(column, row);
    }

    void draw_big_cursor(int column, int row) override
    {
        term_bigcurs_win(column, row);
    }

    void wipe(int column, int row, int cell_count) override
    {
        term_wipe_win(column, row, cell_count);
    }

    /*!
     * @brief 文章を描く
     * @param column 桁
     * @param row 行
     * @param cell_count マス数
     * @param color 色
     * @param text 文章。終端より前の NUL を含められる
     * @details 切り方は TermTextSpan が行う。日本語版は最初の NUL まで、英語版はマス数ぶん。
     */
    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override
    {
        const TermTextSpan span(text, cell_count);
        term_text_win(column, row, cell_count, color, span.view());
    }

    void draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
        const std::vector<uint8_t> &background_attributes, std::string_view background_characters) override
    {
        term_pict_win(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
    }
};

}

/*!
 * @brief Windows の描画と入力を返す
 * @return 全ターミナルで共有する実装
 */
std::shared_ptr<TerminalFrontendOperationsBase> windows_terminal_operations()
{
    static const auto operations = std::make_shared<WindowsTerminalOperations>();
    return operations;
}
