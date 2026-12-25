/*!
 * @file headless-term.cpp
 * @brief 実描画・実入力デバイスを持たない端末フロントエンドの実装
 * @details
 * ウィンドウも端末も開かず、制御サーバ (--control-port) 経由の操作だけでゲームを進める。
 *
 * 描画フックは登録しない。z-termが要求バッファ(term_type::scr)を常に最新に保つため、
 * 描画の実体が無くても制御サーバは画面内容を完全に読み出せる。
 * term_init()が用意する何もしないフックをそのまま使う。
 *
 * リクエストの受け付けそのものは制御サーバが担う。本フロントエンドが行うのは、
 * 入力イベントを持たないことをterm_type::never_eventsで申告し、
 * ゲームの終了時にサーバを止めることだけである。
 */

#include "headless-term/headless-term.h"
#include "bot/bot-control-server.h"
#include "game-option/runtime-arguments.h"
#include "locale/character-encoding.h"
#include "system/system-variables.h"
#include "term/gameterm.h"
#include "term/term-color-types.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include "util/int-char-converter.h"
#include <array>
#include <cstdio>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <tl/expected.hpp>

namespace {

/*!
 * @brief ヘッドレス端末のキーキューの大きさ
 * @details
 * 制御サーバが1リクエストで受け付けるキー列を1度に積み切れるようにする。
 * キューの空きは全体から1つ少ない (term_key_queue_room()) ため、上限より1つ大きく取る。
 */
constexpr auto HEADLESS_TERM_KEY_QUEUE_SIZE = BOT_CONTROL_MAX_KEYS + 1;

std::array<term_type, MAX_TERM_DATA> headless_terms;

//! init_headless_term()がquit_auxを上書きする前に設定されていた終了処理
void (*prev_quit_aux)(std::string_view) = nullptr;

/*!
 * @brief ヘッドレスの描画と入力
 * @details 描画は既定のままにする。依頼だけを処理する。
 */
class HeadlessTerminalOperations : public TerminalFrontendNoOperation {
public:
    int request(TerminalRequest tr, int value) override;
};

/*!
 * @brief ターミナルへの依頼を処理する
 * @param tr 頼む仕事
 * @param value 仕事に添える値
 * @return 保留中のイベントが無い場合1、それ以外は0 (成功)
 * @details
 * 実際に応答が要るのはキー入力イベントだけである。画面消去や描画反映は
 * 要求バッファをそのまま読み出すため何もする必要がなく、音や演出は再生する相手が居ない。
 * 待ち時間の依頼も、演出を見せる相手が居ないため待たずに次の処理へ進む。
 */
int HeadlessTerminalOperations::request(TerminalRequest tr, int value)
{
    if (tr != TerminalRequest::EVENT) {
        return 0;
    }

    if (value == 0) {
        // 取り出せるイベントを持たない。ここで0を返すと、保留中のイベントを取り切ろうとする
        // term_inkey()のループ (z-term.cppを参照) が終わらなくなる
        return 1;
    }

    // 制御サーバが動いている間、入力待ちはterm_inkey_wait_hookが担うためここへは来ない。
    // 来るのはサーバが失われた後 (quit()/core()の後始末で緊急セーブが入力を待つ等) であり、
    // 応答する相手が居ないためキーを積まないとterm_inkey()が無限に待ち続ける
    term_key_push(ESCAPE);
    return 0;
}

/*!
 * @brief 標準エラー出力へ診断メッセージを出力する
 * @param str 出力するメッセージ
 * @details
 * ヘッドレス運用ではメッセージボックスも端末画面も観測できないため、
 * plog()/quit()/core()の出力先を標準エラー出力へ差し替える。
 *
 * メッセージはゲーム内部の文字コード (h-config.h を参照) であり、UTF-8 でなければ、そのまま書くと
 * UTF-8の端末やログでは読めない。標準エラー出力がヘッドレス運用で唯一の情報源になるため、
 * UTF-8へ変換してから出力する (UTF-8 ならそのまま)。
 */
void headless_term_plog(std::string_view str)
{
    if (str.empty()) {
        return;
    }

    // 変換に失敗しても、読めないよりは生のまま出す方が手掛かりになる
    const auto converted = sys_to_utf8(str);
    fmt::println(stderr, "headless-term: {}", converted.value_or(std::string(str)));
    std::fflush(stderr);
}

/*!
 * @brief ゲーム終了時に制御サーバを停止し、上書き前の終了処理へ委譲する
 * @param str 終了理由のメッセージ
 * @details
 * 終了理由のメッセージはquit()/core()が自らplog()へ渡すため、ここでは出力しない。
 * plog_auxもheadless_term_plog()であり、出力すると標準エラー出力へ二重に表示される。
 *
 * 端末の破棄などプラットフォーム側が用意した後始末を飛ばさないよう、上書き前のフックへ委譲する。
 * Unixではmain.cppのquit_hook()がterm_nuke()を呼ぶ。term_nuke()はWindowsでは定義されない
 * (z-term.cppの#ifndef _WIN32) ため、ここから直接呼ぶことはできない。
 */
void headless_term_quit(std::string_view str)
{
    shutdown_bot_control_server();

    if (prev_quit_aux != nullptr) {
        prev_quit_aux(str);
    }
}

/*!
 * @brief ヘッドレス端末を1つ初期化してangband_termsへ登録する
 * @param index angband_terms上の添字
 * @details
 * 画面サイズは--headless-term-sizeで指定された大きさ、指定が無ければ80x24とする。
 * 主端末を80x24より大きくすると、TermCenteredOffsetSetterによる中央寄せのオフセットが付く。
 * これは実際のフロントエンドで大きなウィンドウを使う場合と同じ挙動であり、
 * 制御サーバは要求バッファをそのまま読み出すため、画面の読み取りには影響しない。
 *
 * 描画フックは登録しない。term_init()が何もしないフックを用意するため、
 * 描画するものが無い端末では上書きする必要が無い。
 */
void term_data_init_headless(int index)
{
    auto *t = &headless_terms[index];
    const auto size = arg_headless_term_sizes[index].value_or(TermSize{ TERM_DEFAULT_COLS, TERM_DEFAULT_ROWS });
    term_init(t, size.cols, size.rows, HEADLESS_TERM_KEY_QUEUE_SIZE);

    t->soft_cursor = true;
    t->never_bored = true;
    t->never_events = true;
    t->attr_blank = TERM_WHITE;
    t->char_blank = ' ';

    static const auto operations = std::make_shared<HeadlessTerminalOperations>();
    t->frontend = operations;

    term_activate(t);
    angband_terms[index] = t;
}

/*!
 * @brief ヘッドレス端末の大きさを変える
 * @param index angband_terms上の添字
 * @param size 新しい大きさ
 * @return 成功した場合は値なし、失敗した場合は理由
 * @details
 * 実際のフロントエンドでウィンドウの大きさを変えた時を模倣する。X11版がウィンドウの
 * 大きさの変化を受けた時と同じく、対象の端末を有効にしてterm_resize()を呼び、
 * 元のターミナルへ戻す。再描画は term_resize() が呼ぶ resize() に任せる。
 *
 * 制御サーバがキー入力待ちの間に呼ぶため、X11版がイベントを処理するのと同じ時機になる。
 * 端末の添字の妥当性は制御サーバが確かめる。
 */
tl::expected<void, std::string> resize_headless_term(int index, const TermSize &size)
{
    if (!is_valid_term_size(index, size)) {
        const auto min_size = get_term_min_size(index);
        return tl::make_unexpected(fmt::format("the size must be between {}x{} and {}x{}", min_size.cols, min_size.rows, TERM_MAX_COLS, TERM_MAX_ROWS));
    }

    auto *old = game_term;
    term_activate(&headless_terms[index]);
    term_resize(size.cols, size.rows);
    term_activate(old);
    return {};
}

}

/*!
 * @brief ヘッドレス端末フロントエンドを初期化する
 * @return 初期化に成功した場合0、失敗した場合-1
 * @details
 * 端末を用意するだけで、クライアントの接続は待たない。
 * ヘッドレス端末は取り出せるイベントを持たないため、最初のキー入力待ちが
 * そのまま接続待ちとなり、クライアントが操作を始めるまでゲームは進まない。
 */
errr init_headless_term()
{
    if (!arg_control_port) {
        headless_term_plog("The headless terminal requires the --control-port=<port> option.");
        return -1;
    }

    // 大きさを指定した端末が、作る端末の範囲に収まっているかを確かめる。
    // 範囲外の指定を黙って無視すると、指定した大きさの端末が無い理由が分からなくなる。
    // 端末の数と大きさは別々のオプションのため、引数の順序に依らず全て解釈した後のここで確かめる
    const auto term_count = arg_headless_term_count.value_or(1);
    for (auto i = term_count; i < MAX_TERM_DATA; i++) {
        if (arg_headless_term_sizes[i]) {
            headless_term_plog(fmt::format("The --headless-term-size option specifies the terminal {}, but only {} terminal(s) are created.", i, term_count));
            return -1;
        }
    }

    // ゲームの診断メッセージも標準エラー出力へ出す。制御サーバの診断は
    // report_bot_message() が同じ出力先へ別の接頭辞で出す
    plog_aux = headless_term_plog;
    prev_quit_aux = quit_aux;
    quit_aux = headless_term_quit;
    core_aux = headless_term_quit;

    // pref-gcu.prf・pref-win.prf等を読ませないための上書き。フロントエンド固有の
    // マクロトリガが定義されないため、同じキー列がプラットフォームを問わず同じ結果になる
    ANGBAND_SYS = "headless";

    // 有効範囲はコマンドライン引数の解釈時に保証されている
    // メイン端末を最後に有効化するため、添字の大きい方から初期化する
    for (auto i = term_count; i-- > 0;) {
        term_data_init_headless(i);
    }

    term_screen = &headless_terms[0];

    // 制御サーバから端末の大きさを変えられるようにする (理由はset_bot_term_resizer()を参照)
    set_bot_term_resizer(resize_headless_term);
    return 0;
}
