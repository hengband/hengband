/*!
 * @file main-win-window-clipboard.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief 選択範囲をクリップボードへ書く
 */

#include "main-win/main-win-window-clipboard.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-utils.h"
#include "term/z-term.h"
#include <cstring>
#include <string>
#include <string_view>

namespace {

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
 * @return 書けたときは真。失敗したときは、今の中身を消さずに残す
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
