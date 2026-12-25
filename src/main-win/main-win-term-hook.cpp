/*!
 * @file main-win-term-hook.cpp
 * @brief セル描画以外のターミナルフック
 */

#include "main-win/main-win-term-hook.h"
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
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-wndproc.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/term-color-types.h"
#include "util/angband-files.h"
#include "util/enum-converter.h"
#include "view/map-tile-layout.h"
#include "world/world.h"
#include <cstddef>
#include <cstdint>
#include <string_view>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief 文章とマス数を覚える
 * @param source 終端までの文章。終端より前の NUL を含めるときは、その長さの string_view を渡す
 * @param cell_count マス数。英語版の範囲に使う
 */
TermTextSpan::TermTextSpan(const std::string_view source, const int cell_count)
    : text(source)
    , cells(cell_count)
{
}

/*!
 * @brief 描画関数へ渡す文章の範囲を返す
 * @return 日本語版は終端まで。英語版はマス数ぶん
 * @details 判定はこの関数の中で 1 回だけ行う。
 */
std::string_view TermTextSpan::view() const
{
#ifdef JP
    const auto end = this->text.find('\0');
    if (end == std::string_view::npos) {
        return this->text;
    }
    return this->text.substr(0, end);
#else
    return this->text.substr(0, static_cast<std::size_t>(this->cells));
#endif
}

/*!
 * @brief グラフィクスのモードと倍寸法を覚える
 * @param mode 変更後のモード
 * @param double_size original_tiles::double_map_size
 */
OriginalTerrainBigtile::OriginalTerrainBigtile(const GraphicsMode mode, const bool double_size)
    : tile_mode(mode)
    , double_map_size(double_size)
{
}

/*!
 * @brief ビッグタイルを強制するか
 * @return オリジナル地形で、倍寸法のとき true
 */
bool OriginalTerrainBigtile::forces_bigtile() const
{
    return this->tile_mode == GraphicsMode::ORIGINAL_TERRAIN && this->double_map_size;
}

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

/*!
 * @brief Create and initialize a "term_data" given a title
 * @param td 登録するターミナル
 */
void term_data_link(term_data *td)
{
    term_type *t = &td->t;
    term_init(t, td->cols, td->rows, FILE_READ_BUFF_SIZE);
    t->soft_cursor = true;
    t->higher_pict = true;
    t->attr_blank = TERM_WHITE;
    t->char_blank = ' ';
    t->user_hook = term_user_win;
    t->request_hook = term_request_win;
    t->curs_hook = term_curs_win;
    t->bigcurs_hook = term_bigcurs_win;
    t->wipe_hook = term_wipe_win;
    // 文章フックの引数は concptr で、関数ポインタの型は変えられない。
    // 終端で切れる string_view にすると、英語版はマス数の途中にある NUL を落とす。
    // 日本語版は終端までの長さで、英語版はマス数の長さで作る。切り方は TermTextSpan が行う。
    t->text_hook = [](TERM_LEN column, TERM_LEN row, int cell_count, TERM_COLOR color, concptr text) -> errr {
#ifdef JP
        const auto source = std::string_view(text);
#else
        const auto source = std::string_view(text, static_cast<std::size_t>(cell_count));
#endif
        const TermTextSpan span(source, cell_count);
        return term_text_win(column, row, cell_count, color, span.view());
    };
    t->pict_hook = term_pict_win;
    t->data = (vptr)(td);
}
