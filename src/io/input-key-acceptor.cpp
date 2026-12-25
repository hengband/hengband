#include "io/input-key-acceptor.h"
#include "cmd-io/macro-util.h"
#include "core/window-redrawer.h"
#include "game-option/input-options.h"
#include "game-option/map-screen-options.h"
#include "io/macro-configurations-store.h"
#include "io/signal-handlers.h"
#include "locale/character-encoding.h"
#include "locale/multibyte-char.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/z-term.h"
#include "window/display-sub-windows.h"
#include "world/world.h"

bool inkey_base; /* See the "inkey()" function */
bool inkey_xtra; /* See the "inkey()" function */
bool inkey_scan; /* See the "inkey()" function */
bool inkey_flag; /* See the "inkey()" function */

int num_more = 0;

/*
 * This special pointer allows a sequence of keys to be "inserted" into
 * the stream of keys returned by "inkey()".  This key sequence will not
 * trigger any macros, and cannot be bypassed by the Borg.  It is used
 * in Angband to handle "keymaps".
 */
concptr inkey_next = nullptr;

namespace {
constexpr char GROUP_SEPARATOR = 29;
constexpr char RECORD_SEPARATOR = 30;
constexpr char UNIT_SEPARATOR = 31;

//! Save macro trigger string for use in inkey_special()
char inkey_macro_trigger_string[MAX_MACRO_TRIGGER_LENGTH + 1];

//! Meaning inside a "macro action", do not match any macros until Record Separator is found.
bool parse_macro = false;

//! Meaning inside a "macro trigger", strip all keypresses until a low ascii value is found.
bool parse_under = false;
}

/*!
 * @brief 全ての端末に、描いてまだ画面に反映していない内容を反映する
 * @details
 * fresh_once などで描画を止めている間 (never_fresh) にサブウィンドウに描いた内容は画面に出ておらず、
 * 描き直しの要求も残っていないことがある。変更の無い端末は term_fresh() がすぐに戻る。
 * まだ一度も使っていないサブウィンドウは、有効にする (init_hook を呼ぶ) ことになるので外す。
 * curses 版ではカーソルが最後に反映した端末に置かれるので、メイン画面を最後に反映し、メイン画面を有効にして戻る。
 */
void fresh_all_terms()
{
    for (auto i = 1U; i < angband_terms.size(); ++i) {
        if ((angband_terms[i] != nullptr) && angband_terms[i]->active_flag) {
            term_activate(angband_terms[i]);
            term_fresh();
        }
    }

    term_activate(angband_terms[0]);
    term_fresh();
}

/*!
 * @brief 入力を待つ前に、メイン画面の描き直しの要求を処理する
 * @details
 * 描き直しでメイン画面のカーソル位置がずれるので戻す。
 * サブウィンドウの描き直しと画面への反映は、呼び出し元の inkey() がほかの入力待ちと共通に行う。
 */
static void redraw_main_screen_before_input()
{
    term_activate(angband_terms[0]);
    auto [x, y] = term_locate();

    // コマンドの入力を待つとき (inkey_flag) だけ比べる。M コマンドの中の入力待ちなどで比べると、
    // 前のメッセージがいったん灰色で描かれ、コマンドの終わりに白に戻ってちらつく
    if (inkey_flag) {
        request_message_redraw_if_color_changed();
    }
    redraw_stuff(p_ptr);

    term_activate(angband_terms[0]);
    term_gotoxy(x, y);
}

/*
 * Cancel macro action on the queue
 */
static void forget_macro_action()
{
    if (!parse_macro) {
        return;
    }

    while (true) {
        const auto ch = term_inkey(false, true);
        if ((ch == '\0') || (ch == RECORD_SEPARATOR)) {
            break;
        }
    }

    parse_macro = false;
}

/*
 * Helper function called only from "inkey()"
 *
 * This function does almost all of the "macro" processing.
 *
 * We use the "term_key_push()" function to handle "failed" macros, as well
 * as "extra" keys read in while choosing the proper macro, and also to hold
 * the action for the macro, plus a special Record Separator indicating
 * that any macro action in progress is complete.  Embedded macros are thus
 * illegal, unless a macro action includes an explicit Record Separator,
 * which would probably be a massive hack, and might break things.
 *
 * Only 500 (0+1+2+...+29+30) milliseconds may elapse between each key in
 * the macro trigger sequence.  If a key sequence forms the "prefix" of a
 * macro trigger, 500 milliseconds must pass before the key sequence is
 * known not to be that macro trigger.
 */
static char inkey_aux()
{
    num_more = 0;
    char ch;
    if (parse_macro) {
        if (ch = term_inkey(false, true); ch == '\0') {
            parse_macro = false;
        }
    } else {
        ch = term_inkey(true, true);
    }

    if (ch == RECORD_SEPARATOR) {
        parse_macro = false;
        return ch;
    }

    if (parse_macro || parse_under) {
        return ch;
    }

    char *buf = inkey_macro_trigger_string;
    size_t p = 0;
    buf[p++] = ch;
    buf[p] = '\0';
    auto k = macro_find_check(buf);
    if (k < 0) {
        return ch;
    }

    auto w = 0;
    while (true) {
        k = macro_find_maybe(buf);
        if (k < 0) {
            break;
        }

        if (ch = term_inkey(false, true); ch != '\0') {
            if (p >= MAX_MACRO_TRIGGER_LENGTH) {
                break;
            }

            buf[p++] = ch;
            buf[p] = '\0';
            w = 0;
        } else {
            w += 1;
            if (w >= 10) {
                break;
            }

            term_request(TerminalRequest::DELAY, w);
        }
    }

    if (k = macro_find_ready(buf); k < 0) {
        while (p > 0) {
            if (term_key_push(buf[--p])) {
                return 0;
            }
        }

        return term_inkey(true, true);
    }

    const auto &pat = macro_patterns[k];
    while (p > pat.length()) {
        if (term_key_push(buf[--p])) {
            return 0;
        }
    }

    parse_macro = true;
    if (term_key_push(RECORD_SEPARATOR)) {
        return 0;
    }

    const auto &act = macro_actions[k];
    auto n = act.length();
    while (n > 0) {
        if (term_key_push(act[--n])) {
            return 0;
        }
    }

    return 0;
}

/*!
 * @brief 次の inkey() がキーマップの動作の文字列 (inkey_next) から読むか
 */
static bool reads_keymap_action()
{
    return (inkey_next != nullptr) && (*inkey_next != '\0') && !inkey_xtra;
}

/*!
 * @brief キー入力を受け付けるメインルーチン / Get a keypress from the user.
 * @param do_all_term_refresh trueであれば、入力を待つ前にメイン画面の描き直しの要求も処理する。デフォルト false
 * @return キーを表すコード
 * @details
 * do_all_term_refresh に関わらず、入力を待つ前に、ダンジョンに入った後ならサブウィンドウの描き直しの要求を処理する。
 * 全ての端末への反映は常に行う。
 */
char inkey(bool do_all_term_refresh)
{
    char ch = 0;
    bool done = false;
    term_type *old = game_term;

    if (reads_keymap_action()) {
        ch = *inkey_next++;
        inkey_base = inkey_xtra = inkey_flag = inkey_scan = false;
        return ch;
    }

    inkey_next = nullptr;
    if (inkey_xtra) {
        parse_macro = false;
        parse_under = false;
        term_flush();
    }

    const auto v = term_get_cursor();

    /* Show the cursor if waiting, except sometimes in "command" mode */
    auto &world = AngbandWorld::get_instance();
    if (!inkey_scan && (!inkey_flag || hilite_player || world.character_icky_depth > 0)) {
        term_set_cursor(true);
    }

    term_activate(angband_terms[0]);
    while (!ch) {
        if (!inkey_base && inkey_scan) {
            if (const auto key = term_inkey(false, false); key == '\0') {
                break;
            }
        }

        if (!done) {
            if (const auto key = term_inkey(false, false); key == '\0') {
                start_term_fresh();
                if (do_all_term_refresh) {
                    redraw_main_screen_before_input();
                }

                // 入力待ちの種類 (コマンド・-more-・確認など) に関わらず、残っているサブウィンドウの描き直しの要求を処理して最新にする。
                // サブウィンドウは、表示が変わる箇所で要求されたものだけを描き直す
                if (world.character_dungeon) {
                    window_stuff_including_deferred(p_ptr);
                }

                fresh_all_terms();

                world.character_saved = false;
                signal_count = 0;
                done = true;
            }
        }

        if (inkey_base) {
            int w = 0;
            if (!inkey_scan) {
                if (ch = term_inkey(true, true); ch == '\0') {
                    break;
                }

                break;
            }

            while (true) {
                if (ch = term_inkey(false, true); ch != '\0') {
                    break;
                } else {
                    w += 10;
                    if (w >= 100) {
                        break;
                    }

                    term_request(TerminalRequest::DELAY, w);
                }
            }

            break;
        }

        ch = inkey_aux();
        if (ch == GROUP_SEPARATOR) {
            ch = 0;
            continue;
        }

        if (parse_under && (ch <= 32)) {
            ch = 0;
            parse_under = false;
        }

        if (ch == RECORD_SEPARATOR) {
            ch = 0;
        } else if (ch == UNIT_SEPARATOR) {
            ch = 0;
            parse_under = true;
        } else if (parse_under) {
            ch = 0;
        }
    }

    term_activate(old);
    term_set_cursor(v != 0);
    inkey_base = inkey_xtra = inkey_flag = inkey_scan = false;
    return ch;
}

/*!
 * @brief inkey() で読んだキーを、次の inkey() で読めるよう戻す
 * @param key 戻すキー
 * @param from_keymap キーマップの動作の文字列 (inkey_next) から読んだキーか
 * @details inkey() はメイン画面の端末のキューから読むので、ほかの端末が有効でもメイン画面の端末のキューに戻す。
 */
static void unread_key(char key, bool from_keymap)
{
    if (from_keymap) {
        inkey_next--;
        return;
    }

    // キューに空きが無ければ積まずにこのキーだけを捨てる (term_keys_push() を参照)
    auto *old = game_term;
    term_activate(angband_terms[0]);
    (void)term_keys_push(std::string_view(&key, 1));
    term_activate(old);
}

/*!
 * @brief 多バイト文字の先頭バイトに続くバイトを読み、文字全体を返す
 * @param lead 入力済みの文字の先頭バイト
 * @return lead に続けて、文字のバイト数になるまで inkey() で読んだバイトをつなげた文字列。
 *         lead が多バイト文字の先頭でなければ (1 バイトの文字や UTF-8 の先頭に来ないバイト、英語版のすべてのバイト) lead だけ。
 *         続くバイトが UTF-8 の後続のバイトでないなど、UTF-8 の文字にならなければ tl::nullopt
 * @details 続くバイトに後続のバイト (80-BF) でないキー (ESC・Enter などや、別の文字の先頭バイト) が来たら、
 * 入力が途中で切れたとみなして文字を捨て、そのキーは読んだところ (キーマップの動作の文字列か、メイン画面の端末のキューの先頭) に戻す
 * (NUL はキューに積めないので捨てる)。
 * 呼び出し側の文字列に NUL や不正な UTF-8 を入れないため、またそのキーの操作を失わないためである。
 * 日本語版では、IME などが入れた波ダッシュ「〜」などを、同梱のデータと同じ全角チルダ「～」などにそろえる
 * (normalize_to_ms_characters() を参照)。
 */
tl::optional<std::string> inkey_multibyte_char(char lead)
{
    std::string ch(1, lead);
    const auto length = mb_char_byte_length(lead);
    if (length == 1) {
        return ch;
    }

    while (ch.length() < length) {
        inkey_base = true;
        const auto from_keymap = reads_keymap_action();
        const auto key = inkey();
        if ((static_cast<unsigned char>(key) & 0xc0) != 0x80) {
            unread_key(key, from_keymap);
            return tl::nullopt;
        }

        ch.push_back(key);
    }

#ifdef JP
    // 後続のバイトがそろっても、冗長な表現やサロゲートの範囲などは UTF-8 の文字にならない
    if (!is_utf8_str(ch)) {
        return tl::nullopt;
    }

    normalize_to_ms_characters(ch);
#endif
    return ch;
}

/*!
 * @brief マクロのトリガーとなるキー列を入力させる
 * @return 入力されたキー列 (最大 MAX_MACRO_TRIGGER_LENGTH バイト)
 * @details
 * 1文字目はキーが押されるまで待ち、以降はキーが途切れるまで読み続ける。
 * 端末への貼り付けやキーリピートでキーが途切れずに届くと上限を超えるため、
 * 上限を超えた分は読み捨てる。残すと次の入力やコマンドとして解釈されてしまう。
 * マクロの照合で読み取るトリガーも同じ長さまでしか扱わないため、これより長いトリガーは照合されない。
 * 前後の flush() は、入力前に溜まったキーや読み切れなかったキーを混ぜないために必要。
 */
std::string inkey_macro_trigger()
{
    flush();
    inkey_base = true;
    std::string trigger;
    for (auto ch = inkey(); ch != '\0'; ch = inkey()) {
        if (trigger.length() < MAX_MACRO_TRIGGER_LENGTH) {
            trigger.push_back(ch);
        }

        inkey_base = true;
        inkey_scan = true;
    }

    flush();
    return trigger;
}

/*
 * Get a keypress from the user.
 * And interpret special keys as internal code.
 *
 * This function is a Mega-Hack and depend on pref-xxx.prf's.
 * Currently works on Linux(UNIX), Windows, and Macintosh only.
 */
int inkey_special(bool numpad_cursor)
{
    static const struct {
        concptr keyname;
        int keyflag;
    } modifier_key_list[] = {
        { "shift-", SKEY_MOD_SHIFT },
        { "control-", SKEY_MOD_CONTROL },
        { nullptr, 0 },
    };

    static const struct {
        bool numpad;
        concptr keyname;
        int keycode;
    } special_key_list[] = {
        { false, "Down]", SKEY_DOWN },
        { false, "Left]", SKEY_LEFT },
        { false, "Right]", SKEY_RIGHT },
        { false, "Up]", SKEY_UP },
        { false, "Page_Up]", SKEY_PGUP },
        { false, "Page_Down]", SKEY_PGDOWN },
        { false, "Home]", SKEY_HOME },
        { false, "End]", SKEY_END },
        { true, "KP_Down]", SKEY_DOWN },
        { true, "KP_Left]", SKEY_LEFT },
        { true, "KP_Right]", SKEY_RIGHT },
        { true, "KP_Up]", SKEY_UP },
        { true, "KP_Page_Up]", SKEY_PGUP },
        { true, "KP_Page_Down]", SKEY_PGDOWN },
        { true, "KP_Home]", SKEY_HOME },
        { true, "KP_End]", SKEY_END },
        { true, "KP_2]", SKEY_DOWN },
        { true, "KP_4]", SKEY_LEFT },
        { true, "KP_6]", SKEY_RIGHT },
        { true, "KP_8]", SKEY_UP },
        { true, "KP_9]", SKEY_PGUP },
        { true, "KP_3]", SKEY_PGDOWN },
        { true, "KP_7]", SKEY_HOME },
        { true, "KP_1]", SKEY_END },
        { false, nullptr, 0 },
    };

    static const struct {
        concptr keyname;
        int keycode;
    } gcu_special_key_list[] = {
        { "A", SKEY_UP },
        { "B", SKEY_DOWN },
        { "C", SKEY_RIGHT },
        { "D", SKEY_LEFT },
        { "1~", SKEY_HOME },
        { "4~", SKEY_END },
        { "5~", SKEY_PGUP },
        { "6~", SKEY_PGDOWN },
        { nullptr, 0 },
    };

    char buf[1024];
    concptr str = buf;
    char key;
    int skey = 0;
    int modifier = 0;
    int i;
    size_t trig_len;

    /*
     * Forget macro trigger ----
     * It's important if we are already expanding macro action
     */
    inkey_macro_trigger_string[0] = '\0';

    key = inkey();
    trig_len = strlen(inkey_macro_trigger_string);
    if (!trig_len) {
        return (int)((unsigned char)key);
    }
    if (trig_len == 1 && parse_macro) {
        char c = inkey_macro_trigger_string[0];
        forget_macro_action();
        return (int)((unsigned char)c);
    }

    ascii_to_text(buf, inkey_macro_trigger_string, sizeof(buf));
    if (prefix(str, "\\[")) {
        str += 2;
        while (true) {
            for (i = 0; modifier_key_list[i].keyname; i++) {
                if (prefix(str, modifier_key_list[i].keyname)) {
                    str += strlen(modifier_key_list[i].keyname);
                    modifier |= modifier_key_list[i].keyflag;
                }
            }

            if (!modifier_key_list[i].keyname) {
                break;
            }
        }

        if (!numpad_as_cursorkey) {
            numpad_cursor = false;
        }

        for (i = 0; special_key_list[i].keyname; i++) {
            if ((!special_key_list[i].numpad || numpad_cursor) && streq(str, special_key_list[i].keyname)) {
                skey = special_key_list[i].keycode;
                break;
            }
        }

        if (skey) {
            forget_macro_action();
            return (skey | modifier);
        }
    }

    if (prefix(str, "\\e[")) {
        str += 3;

        for (i = 0; gcu_special_key_list[i].keyname; i++) {
            if (streq(str, gcu_special_key_list[i].keyname)) {
                return gcu_special_key_list[i].keycode;
            }
        }
    }

    inkey_macro_trigger_string[0] = '\0';
    return (int)((unsigned char)key);
}

/*!
 * @brief 全てのウィンドウの描画を止める
 */
void stop_term_fresh(void)
{
    for (auto &angband_term : angband_terms) {
        if (angband_term != nullptr) {
            angband_term->never_fresh = true;
        }
    }
}

/*!
 * @brief 全てのウィンドウの描画を再開する
 */
void start_term_fresh(void)
{
    for (auto &angband_term : angband_terms) {
        if (angband_term != nullptr) {
            angband_term->never_fresh = false;
        }
    }
}

/*!
 * @brief マクロ実行中かの判定関数
 * @return 実行中であればtrue
 */
bool macro_running(void)
{
    /* マクロ展開中のみ詳細に判定する */
    if (parse_macro) {
        /* 最終入力を展開した直後はキューに区切りだけが残る */
        if (term_key_queue_pending(*angband_terms[0]) != 1) {
            return true;
        }

        /* 最終入力の処理中はまだtrueを返す */
        if (inkey_next && *inkey_next && !inkey_xtra) {
            return true;
        }

        return false;
    }

    return false;
}
