#pragma once

/*
 * Copyright (c) 1997 Ben Harrison
 *
 * This software may be copied and distributed for educational, research,
 * and not for profit purposes provided that this copyright and statement
 * are included in all such copies.
 */

#include "system/h-basic.h"
#include "term/term-char.h"
#include <cstdint>
#include <memory>
#include <stack>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <utility>
#include <vector>

/*!
 * @brief 画面の1マスの色と文字
 */
struct TermCellSymbol {
    TERM_COLOR color; //!< 色
    TermChar character; //!< 文字。全角文字は左のマスに文字全体を持ち、右のマスは文字を持たない
};

/*!
 * @brief A term_win is a "window" for a Term
 */
class term_win {
public:
    static std::unique_ptr<term_win> create(TERM_LEN w, TERM_LEN h);
    std::unique_ptr<term_win> clone() const;
    void resize(TERM_LEN w, TERM_LEN h);
    TermCellSymbol get_cell(int x, int y) const;
    void append_text(int x, int y, int n, std::string &text) const;

    bool cu{}, cv{}; //!< Cursor Useless / Visible codes
    TERM_LEN cx{}, cy{}; //!< Cursor Location (see "Useless")

    std::vector<std::vector<TERM_COLOR>> a; //!< Array[h*w] -- Attribute array
    std::vector<std::vector<TermChar>> c; //!< Array[h*w] -- Character array (全角文字は左のマスに文字全体を持つ)

    std::vector<std::vector<TERM_COLOR>> ta; //!< Note that the attr pair at(x, y) is a[y][x]
    std::vector<std::vector<char>> tc; //!< Note that the char pair at(x, y) is c[y][x]

private:
    term_win(TERM_LEN w, TERM_LEN h);
};

/*!
 * @brief term実装構造体 / An actual "term" structure
 */
struct term_type {
    vptr user{}; //!< Extra "user" info (used by application)
    vptr data{}; //!< Extra "data" info (used by implementation)

    bool user_flag{}; //!< Flag "user_flag" An extra "user" flag (used by application)
    bool data_flag{}; //!< Flag "data_flag" An extra "data" flag (used by implementation)

    bool active_flag{}; //!< Flag "active_flag" This "term" is "active"
    bool mapped_flag{}; //!< Flag "mapped_flag" This "term" is "mapped"
    bool total_erase{}; //!< Flag "total_erase" This "term" should be fully erased
    bool fixed_shape{}; //!< Flag "fixed_shape" This "term" is not allowed to resize
    bool icky_corner{}; //!< Flag "icky_corner" This "term" has an "icky" corner grid
    bool soft_cursor{}; //!< Flag "soft_cursor" This "term" uses a "software" cursor
    bool always_pict{}; //!< Flag "always_pict" Use the "Term_pict()" routine for all text
    bool higher_pict{}; //!< Flag "higher_pict" Use the "Term_pict()" routine for special text
    bool always_text{}; //!< Flag "always_text" Use the "Term_text()" routine for invisible text
    bool unused_flag{}; //!< Flag "unused_flag" Reserved for future use
    bool never_bored{}; //!< Flag "never_bored" Never call the "TERM_XTRA_BORED" action
    bool never_frosh{}; //!< Flag "never_frosh" Never call the "TERM_XTRA_FROSH" action
    bool never_fresh{}; //!< Flag "never_fresh" Never redraw the Term
    bool never_events{}; //!< Flag "never_events" This "term" never produces input events by itself
    bool has_drawn_zoom_tiles{}; //!< 拡大タイルを描いたことがあるか (一度立てたら戻さない。無ければセルに書くときに拡大タイルの範囲を調べない)

    byte attr_blank{}; //!< Value "attr_blank" Use this "attr" value for "blank" grids
    char char_blank{}; //!< Value "char_blank" Use this "char" value for "blank" grids

    std::vector<char> key_queue; //!< Keypress Queue -- various data / Keypress Queue -- pending keys
    uint16_t key_head{};
    uint16_t key_tail{};
    uint16_t key_xtra{};
    uint16_t key_size{};

    TERM_LEN wid{}; //!< Window Width(max 255)
    TERM_LEN hgt{}; //!< Window Height(max 255)

    tl::optional<TERM_LEN> centered_wid{};
    tl::optional<TERM_LEN> centered_hgt{};

    TERM_LEN offset_x{};
    TERM_LEN offset_y{};

    TERM_LEN y1{}; //!< Minimum modified row
    TERM_LEN y2{}; //!< Maximum modified row

    std::vector<TERM_LEN> x1; //!< Minimum modified column(per row)
    std::vector<TERM_LEN> x2; //!< Maximum modified column(per row)

    std::unique_ptr<term_win> old; //!< Displayed screen image
    std::unique_ptr<term_win> scr; //!< Requested screen image

    std::unique_ptr<term_win> tmp; //!< Temporary screen image
    std::stack<std::unique_ptr<term_win>> mem_stack; //!< Memorized screen image stack

    void (*init_hook)(term_type *t){}; //!< Hook for init - ing the term
    void (*nuke_hook)(term_type *t){}; //!< Hook for nuke - ing the term

    errr (*user_hook)(int n){}; //!< ユーザ設定項目実装部 / Hook for user actions
    errr (*xtra_hook)(int n, int v){}; //!< 拡張機能実装部 / Hook for extra actions
    errr (*curs_hook)(TERM_LEN x, TERM_LEN y){}; //!< カーソル描画実装部 / Hook for placing the cursor
    errr (*bigcurs_hook)(TERM_LEN x, TERM_LEN y){}; //!< 大型タイル時カーソル描画実装部 / Hook for placing the cursor on bigtile mode
    errr (*wipe_hook)(TERM_LEN x, TERM_LEN y, int n){}; //!< 指定座標テキスト消去実装部 / Hook for drawing some blank spaces
    /*!
     * @brief テキスト描画実装部 / Hook for drawing a string of chars using an attr
     * @details n は描画するマス数。s は n マスの文字を並べた文字列で、2マス幅の文字は1文字で2マスを占める。
     */
    errr (*text_hook)(TERM_LEN x, TERM_LEN y, int n, TERM_COLOR a, concptr s){};
    void (*resize_hook)(){}; //!< 画面リサイズ実装部
    /*!
     * @brief タイル描画実装部 / Hook for drawing a sequence of special attr / char pairs
     * @details マス数は foreground_attributes の要素数。background_attributes と二つの文字配列も同じ長さで、行全体でも書き戻す先でもない。
     * 文字配列は終端の '\0' では切らない。2マス幅の文字の右のマスは '\0' である。
     */
    errr (*pict_hook)(TERM_LEN x, TERM_LEN y, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
        const std::vector<uint8_t> &background_attributes, std::string_view background_characters){};

    // std::unique_ptr をメンバに持つため、コピーはできない。
    // コピーコンストラクタ/コピー代入演算子が暗黙に削除されたという
    // MSVCの警告を避けるためコンストラクタ等を明示的に定義する。
    term_type() = default;
    ~term_type() = default;
    term_type(const term_type &) = delete;
    term_type &operator=(const term_type &) = delete;
    term_type(term_type &&) = default;
    term_type &operator=(term_type &&) = default;
};

class TermOffsetSetter {
public:
    TermOffsetSetter(tl::optional<TERM_LEN> x, tl::optional<TERM_LEN> y);
    ~TermOffsetSetter();
    TermOffsetSetter(const TermOffsetSetter &) = delete;
    TermOffsetSetter &operator=(const TermOffsetSetter &) = delete;
    TermOffsetSetter(TermOffsetSetter &&) = delete;
    TermOffsetSetter &operator=(TermOffsetSetter &&) = delete;

private:
    term_type *term;
    TERM_LEN orig_offset_x;
    TERM_LEN orig_offset_y;
};

class TermCenteredOffsetSetter {
public:
    TermCenteredOffsetSetter(tl::optional<TERM_LEN> width, tl::optional<TERM_LEN> height);
    ~TermCenteredOffsetSetter();
    TermCenteredOffsetSetter(const TermCenteredOffsetSetter &) = delete;
    TermCenteredOffsetSetter &operator=(const TermCenteredOffsetSetter &) = delete;
    TermCenteredOffsetSetter(TermCenteredOffsetSetter &&) = delete;
    TermCenteredOffsetSetter &operator=(TermCenteredOffsetSetter &&) = delete;

private:
    tl::optional<TermOffsetSetter> tos;
    term_type *term;
    tl::optional<TERM_LEN> orig_centered_wid;
    tl::optional<TERM_LEN> orig_centered_hgt;
};

/**** Available Constants ****/

/*
 * Definitions for the "actions" of "term_xtra()"
 *
 * These values may be used as the first parameter of "term_xtra()",
 * with the second parameter depending on the "action" itself.  Many
 * of the actions shown below are optional on at least one platform.
 *
 * The "TERM_XTRA_EVENT" action uses "v" to "wait" for an event.
 * When "v" is false, it must return zero if it processed a pending event,
 * and non-zero if no event was pending; callers repeat the call until it
 * returns non-zero in order to drain the queue.
 * The "TERM_XTRA_SHAPE" action uses "v" to "show" the cursor
 * The "TERM_XTRA_FROSH" action uses "v" for the index of the row
 * The "TERM_XTRA_SOUND" action uses "v" for the index of a sound
 * The "TERM_XTRA_ALIVE" action uses "v" to "activate" (or "close")
 * The "TERM_XTRA_LEVEL" action uses "v" to "resume" (or "suspend")
 * The "TERM_XTRA_DELAY" action uses "v" as a "millisecond" value
 *
 * The other actions do not need a "v" code, so "zero" is used.
 */
constexpr auto TERM_XTRA_EVENT = 1; /* Process some pending events */
constexpr auto TERM_XTRA_FLUSH = 2; /* Flush all pending events */
constexpr auto TERM_XTRA_CLEAR = 3; /* Clear the entire window */
constexpr auto TERM_XTRA_SHAPE = 4; /* Set cursor shape (optional) */
constexpr auto TERM_XTRA_FROSH = 5; /* Flush one row (optional) */
constexpr auto TERM_XTRA_FRESH = 6; /* Flush all rows (optional) */
constexpr auto TERM_XTRA_NOISE = 7; /* Make a noise (optional) */
constexpr auto TERM_XTRA_SOUND = 8; /* Make a sound (optional) */
constexpr auto TERM_XTRA_BORED = 9; /* Handle stuff when bored (optional) */
constexpr auto TERM_XTRA_REACT = 10; /* React to global changes (optional) */
constexpr auto TERM_XTRA_ALIVE = 11; /* Change the "hard" level (optional) */
constexpr auto TERM_XTRA_LEVEL = 12; /* Change the "soft" level (optional) */
constexpr auto TERM_XTRA_DELAY = 13; /* Delay some milliseconds (optional) */
constexpr auto TERM_XTRA_MUSIC_BASIC = 14; /* Play a music(basic) (optional) */
constexpr auto TERM_XTRA_MUSIC_DUNGEON = 15; /* Play a music(dungeon) (optional) */
constexpr auto TERM_XTRA_MUSIC_QUEST = 16; /* Play a music(quest) (optional) */
constexpr auto TERM_XTRA_MUSIC_TOWN = 17; /* Play a music(floor) (optional) */
constexpr auto TERM_XTRA_MUSIC_MONSTER = 18; /* Play a music(monster) (optional) */
constexpr auto TERM_XTRA_MUSIC_MUTE = 19;
constexpr auto TERM_XTRA_SCENE = 20; /* React to scene changes (optional) */

/**** Available Variables ****/
extern term_type *game_term;

/*!
 * @brief キー入力待ちの間に繰り返し呼ばれるフック
 * @details
 * 設定されている場合、term_inkey()はフロントエンドに入力待ちをブロックさせず、
 * 保留中のイベントの取り出しと本フックの呼び出しを交互に行う。
 * ゲームがキー入力を待っている間だけ別の仕事をさせたい場合に用いる。
 * 未設定 (nullptr) の場合はフロントエンドが従来通りブロックして入力を待つ。
 *
 * 本フックは待ち続けるのではなく、短時間で戻ってくること。
 */
extern void (*term_inkey_wait_hook)();

class DisplaySymbol;
class DisplaySymbolPair;
void term_user();
void term_xtra(int n, int v);

void term_queue_char(TERM_LEN x, TERM_LEN y, const DisplaySymbolPair &symbol_pair);
bool term_queue_bigchar(TERM_LEN x, TERM_LEN y, const DisplaySymbolPair &symbol_pair);

void term_fresh();
void term_fresh_force();
void term_set_cursor(bool v);
errr term_gotoxy(TERM_LEN x, TERM_LEN y);
void term_draw(int x, int y, const DisplaySymbol &symbol);
void term_addch(const DisplaySymbol &symbol);
void term_add_bigch(const DisplaySymbol &symbol);
errr term_addstr(int n, TERM_COLOR a, std::string_view sv);
void term_putch(int x, int y, const DisplaySymbol &symbol);
void term_putstr(int x, int y, int n, TERM_COLOR a, std::string_view sv);
void term_erase(int x, int y, tl::optional<int> n_opt = tl::nullopt);
void term_clear();
void term_redraw();
void term_redraw_section(int x1, int y1, int x2, int y2);

int term_get_cursor();
std::pair<int, int> term_get_size();
std::pair<int, int> term_locate();
tl::optional<TermCellSymbol> term_what_cell(int x, int y);

void term_flush();
errr term_key_push(int k);
int term_key_queue_pending(const term_type &term);
int term_key_queue_room();
errr term_keys_push(std::string_view keys);
errr term_keys_append(std::string_view keys);
char term_inkey(bool wait, bool take);

void term_save();
void term_load(bool should_load_all);

void term_resize(int w, int h);

void term_activate(term_type *t);

void term_init(term_type *t, int w, int h, int k);

#ifdef JP
void term_putstr_v(int x, int y_initial, uint8_t color, std::string_view sv);
#endif

#ifndef _WIN32
errr term_nuke(term_type *t);
#endif
