/*!
 * @file main-win-window-input.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief ウィンドウのキー入力と、マウス選択のコピー
 */

#include "main-win/main-win-window-input.h"
#include "io/input-key-acceptor.h"
#include "main-win/main-win-macro-key.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-utils.h"
#include "term/gameterm.h"
#include "term/z-term.h"
#include "util/bit-flags-calculator.h"
#include <cstdint>
#include <cstring>
#include <string>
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

/*!
 * @brief 選択範囲の各行を、クリップボード用の文字列にする
 * @param selected コピーする範囲
 * @return 複数行のときは、行の区切りを含んだ文字列
 */
std::string selected_text(const CellRange &selected)
{
    ClipboardRows clipboard;
    for (auto i = 0; i < selected.rows; i++) {
        std::string row;
        data[0].t.scr->append_text(selected.origin_column, selected.origin_row + i, selected.columns, row);
        clipboard.rows.push_back(std::move(row));
    }
    return clipboard.text();
}

/*!
 * @brief 終端の NUL を含めて、クリップボードへ書く
 * @param hwnd クリップボードを開くウィンドウ
 * @param format CF_UNICODETEXT または CF_TEXT
 * @param text 書く文字列。終端の NUL は長さに含めない
 * @return 書けたときは真。EmptyClipboard() の前に失敗したときは、今の中身を残す。EmptyClipboard() のあとで SetClipboardData() が失敗したときは、元の中身は戻らない
 */
template <typename Char>
bool write_clipboard(const HWND hwnd, const UINT format, const std::basic_string_view<Char> text)
{
    const auto clipboard_size = (text.length() + 1) * sizeof(text[0]);
    const auto handle = GlobalAlloc(GHND, clipboard_size);
    if (handle == NULL) {
        return false;
    }

    auto *locked = GlobalLock(handle);
    if (locked == NULL) {
        GlobalFree(handle);
        return false;
    }

    std::memcpy(locked, text.data(), clipboard_size);
    GlobalUnlock(handle);
    if (!OpenClipboard(hwnd)) {
        GlobalFree(handle);
        return false;
    }

    EmptyClipboard();
    if (SetClipboardData(format, handle) == NULL) {
        CloseClipboard();
        GlobalFree(handle);
        return false;
    }

    CloseClipboard();
    return true;
}

}

WindowKeyInput WindowKeyInput::instance;
CellSelection WindowSelection::selection;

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
    const auto &macro_keys = MacroKeyTable::get_instance();
    chord.special = macro_keys.is_special(virtual_key) || (alt && !macro_keys.is_ignored(virtual_key));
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

/*!
 * @brief 選択範囲の文字をクリップボードへ書き、ターミナルを描き直す
 * @param hwnd クリップボードを開くウィンドウ
 * @param selected コピーする範囲
 * @details 日本語版は UTF-16 の CF_UNICODETEXT、英語版は CF_TEXT で渡す。変換や確保に失敗したときは、今の中身を消さない。
 */
void WindowClipboard::copy_selection(const HWND hwnd, const CellRange &selected)
{
    const auto text = selected_text(selected);
#ifdef JP
    constexpr auto clipboard_format = CF_UNICODETEXT;
    to_wchar wide_text(text);
    if (wide_text.wc_str() == nullptr) {
        return;
    }
    const std::wstring_view clipboard_text(wide_text.wc_str());
#else
    constexpr auto clipboard_format = CF_TEXT;
    const std::string_view clipboard_text(text);
#endif
    if (!write_clipboard(hwnd, clipboard_format, clipboard_text)) {
        return;
    }

    term_redraw();
}

/*!
 * @brief マウスボタンを押したマスから、選択を始める
 * @param td メインのターミナル
 * @param lparam クライアント座標
 * @return メッセージを処理した
 * @details マクロの実行中は、選択を始めない。
 */
LRESULT WindowSelection::on_button_down(term_data *td, const LPARAM lparam)
{
    if (macro_running()) {
        return 0;
    }

    const auto column = CellHit{ LOWORD(lparam), td->tile_wid, td->cols }.cell();
    const auto row = CellHit{ HIWORD(lparam), td->tile_hgt, td->rows }.cell();
    selection.begin(column, row);
    return 0;
}

/*!
 * @brief ドラッグ中の範囲を反転する
 * @param hwnd 反転を描くウィンドウ
 * @param td メインのターミナル
 * @param lparam クライアント座標
 * @return メッセージを処理した
 */
LRESULT WindowSelection::on_mouse_move(const HWND hwnd, term_data *td, const LPARAM lparam)
{
    if (!selection.is_tracking()) {
        return 0;
    }

    const auto column = CellHit{ LOWORD(lparam), td->tile_wid, td->cols }.cell();
    const auto row = CellHit{ HIWORD(lparam), td->tile_hgt, td->rows }.cell();
    const auto drag = selection.drag(column, row);
    if (!drag) {
        return 0;
    }

    if (const auto &previous = drag->previous) {
        term_inversed_area(hwnd, previous->origin_column, previous->origin_row, previous->columns, previous->rows);
    }
    const auto &next = drag->next;
    term_inversed_area(hwnd, next.origin_column, next.origin_row, next.columns, next.rows);
    return 0;
}

/*!
 * @brief 選択範囲をクリップボードへ書く
 * @param hwnd クリップボードを開くウィンドウ
 * @return メッセージを処理した
 */
LRESULT WindowSelection::on_button_up(const HWND hwnd)
{
    const auto selected = selection.finish();
    if (!selected) {
        return 0;
    }

    WindowClipboard::copy_selection(hwnd, *selected);
    return 0;
}
