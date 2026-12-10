/*!
 * @file main-win-window-key.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウのキー入力をゲームのキーキューへ積む
 */

#include "main-win/main-win-window-key.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndproc.h"
#include "term/gameterm.h"
#include "util/bit-flags-calculator.h"
#include <cstdint>
#include <string_view>

namespace {

/*!
 * @brief キーをキューへ追加する
 * @param key 追加するコード。0 はキーにしない
 * @return 拒否したときは -1、積めたときは 0、キューが一周したときは 1
 */
int enqueue_key(const int key)
{
    if (!key) {
        return -1;
    }

    game_term->key_queue[game_term->key_head++] = static_cast<char>(key);
    if (game_term->key_head == game_term->key_size) {
        game_term->key_head = 0;
    }

    if (game_term->key_head != game_term->key_tail) {
        return 0;
    }

    return 1;
}

/*!
 * @brief マルチバイト文字列を、1 バイトずつキーキューへ積む
 * @param text 内部の文字コードの文字列
 */
void enqueue_text(const std::string_view text)
{
    for (const auto unit : text) {
        (void)enqueue_key(unit);
    }
}

}

WindowKeyInput WindowKeyInput::instance;

/*!
 * @brief 共有しているキー入力を返す
 * @return プロセスに 1 つある入力状態
 */
WindowKeyInput &WindowKeyInput::get_instance()
{
    return instance;
}

/*!
 * @brief キーダウンを、マクロ用のキー列か通常の文字入力にする
 * @param wparam 仮想キー
 * @param lparam スキャンコードと拡張ビット
 * @return キーを消費したときは真。偽のときは、ウィンドウ手続きの既定処理へ渡す
 */
bool WindowKeyInput::on_keydown(const WPARAM wparam, const LPARAM lparam)
{
    const auto control = any_bits(static_cast<uint16_t>(GetKeyState(VK_CONTROL)), 0x8000);
    const auto shift = any_bits(static_cast<uint16_t>(GetKeyState(VK_SHIFT)), 0x8000);
    const auto alt = any_bits(static_cast<uint16_t>(GetKeyState(VK_MENU)), 0x8000);
    const auto virtual_key = static_cast<uint8_t>(wparam);
    SpecialKeyChord chord;
    chord.control = control;
    chord.shift = shift;
    chord.alt = alt;
    chord.special = special_key[virtual_key] || (alt && !ignore_key[virtual_key]);
    chord.virtual_key = static_cast<int>(wparam);
    chord.extended = any_bits(static_cast<uint32_t>(lparam), 0x1000000U);
    chord.scan_code = LOBYTE(HIWORD(lparam));
    const auto keys = chord.keys();
    this->drop_next_character = keys.drop_next_character;
    if (!keys.consumed) {
        return false;
    }

    for (const auto code : keys.codes) {
        (void)enqueue_key(code);
    }
    return true;
}

/*!
 * @brief WM_CHAR の文字を、内部の文字コードにしてキー入力に積む
 * @param unit 受け取った文字 (UTF-16 の 1 単位)
 * @details 日本語版 (内部の文字コードは UTF-8) では、サロゲートペアの文字が上位と下位の 2 回の WM_CHAR に分かれて届く。
 * 上位サロゲートを覚えておき、続く下位サロゲートと合わせて変換する。
 * 英語版では、サロゲートペアの文字は変換できないので、1 単位ずつ変換する。
 * キーダウンで処理したキーの WM_CHAR は捨てる。
 */
void WindowKeyInput::on_char(const WCHAR unit)
{
    const auto decoded = this->decoder.take(static_cast<char16_t>(unit), this->drop_next_character);
    if (this->drop_next_character) {
        this->drop_next_character = false;
    }
    if (decoded.action != Utf16KeyUnit::Action::Encode) {
        return;
    }

    if (decoded.pair) {
        const WCHAR pair[] = { static_cast<WCHAR>(decoded.first), static_cast<WCHAR>(decoded.second), L'\0' };
        auto text = to_multibyte(pair);
        if (text.c_str() == nullptr) {
            return;
        }
        enqueue_text(std::string_view(text.c_str()));
        return;
    }

    const WCHAR text_units[] = { static_cast<WCHAR>(decoded.first), L'\0' };
    auto text = to_multibyte(text_units);
    if (text.c_str() == nullptr) {
        return;
    }
    enqueue_text(std::string_view(text.c_str()));
}
