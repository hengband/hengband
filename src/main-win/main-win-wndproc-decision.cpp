/*!
 * @file main-win-wndproc-decision.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief ウィンドウ手続きの、ウィンドウを使わない判定
 */

#include "main-win/main-win-wndproc-decision.h"
#include "locale/language-switcher.h"
#include "term/gameterm.h"
#include "util/string-processor.h"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief 特殊キーをマクロ用のキー列にする
 * @return 通常キーは consumed が偽。Alt のときは続く文字入力を捨てる
 * @details テンキー側のキーは drop_next_character を真にする。拡張ビットでテンキー判定が反転する。
 */
SpecialKeyChord::Keys SpecialKeyChord::keys() const
{
    Keys result;
    result.drop_next_character = this->alt;
    if (!this->special) {
        return result;
    }

    result.consumed = true;
    auto numpad = false;
    switch (this->virtual_key) {
    case VK_DIVIDE:
        result.drop_next_character = true;
        [[fallthrough]];
    case VK_RETURN:
        numpad = this->extended;
        break;
    case VK_NUMPAD0:
    case VK_NUMPAD1:
    case VK_NUMPAD2:
    case VK_NUMPAD3:
    case VK_NUMPAD4:
    case VK_NUMPAD5:
    case VK_NUMPAD6:
    case VK_NUMPAD7:
    case VK_NUMPAD8:
    case VK_NUMPAD9:
    case VK_ADD:
    case VK_MULTIPLY:
    case VK_SUBTRACT:
    case VK_SEPARATOR:
    case VK_DECIMAL:
        result.drop_next_character = true;
        [[fallthrough]];
    case VK_CLEAR:
    case VK_HOME:
    case VK_END:
    case VK_PRIOR:
    case VK_NEXT:
    case VK_INSERT:
    case VK_DELETE:
    case VK_UP:
    case VK_DOWN:
    case VK_LEFT:
    case VK_RIGHT:
        numpad = !this->extended;
        break;
    }

    result.codes.push_back(31);
    if (this->control) {
        result.codes.push_back('C');
    }
    if (this->shift) {
        result.codes.push_back('S');
    }
    if (this->alt) {
        result.codes.push_back('A');
    }
    result.codes.push_back('x');
    if (numpad) {
        result.codes.push_back('K');
    }
    const auto scan = static_cast<uint8_t>(this->scan_code);
    result.codes.push_back(hexify_upper(scan));
    result.codes.push_back(hexify_lower(scan));
    result.codes.push_back(13);
    return result;
}

/*!
 * @brief UTF-16 の 1 単位を、符号化するか覚えておくかに分ける
 * @param unit 届いた 1 単位
 * @param drop キーダウンで処理済みなら真。この単位は捨てる
 * @return 上位サロゲートは Hold。対が揃ったときだけ Encode で 2 単位
 * @details 日本語版だけサロゲートを組む。捨てるときも、覚えていた上位は消す。
 */
Utf16KeyUnit Utf16KeyDecoder::take(char16_t unit, bool drop)
{
#ifdef JP
    const auto previous_high = this->pending_high;
    this->pending_high = 0;
#else
    (void)this->pending_high;
#endif
    if (drop) {
        return {};
    }

#ifdef JP
    if (unit >= 0xD800 && unit <= 0xDBFF) {
        this->pending_high = unit;
        Utf16KeyUnit held;
        held.action = Utf16KeyUnit::Action::Hold;
        return held;
    }
    if (unit >= 0xDC00 && unit <= 0xDFFF) {
        if (previous_high != 0) {
            Utf16KeyUnit encoded;
            encoded.action = Utf16KeyUnit::Action::Encode;
            encoded.pair = true;
            encoded.first = previous_high;
            encoded.second = unit;
            return encoded;
        }
        return {};
    }
#endif
    Utf16KeyUnit encoded;
    encoded.action = Utf16KeyUnit::Action::Encode;
    encoded.first = unit;
    return encoded;
}

/*!
 * @brief 画素位置をマス番号にする
 * @return タイル幅で割った値。末尾のマスを超えない
 */
int CellHit::cell() const
{
    return std::min(this->pixel / this->tile_size, this->cell_count - 1);
}

/*!
 * @brief 始点と現在位置を、左上と大きさにする
 * @return 両端を含む桁数と行数
 */
CellRange CellSpan::range() const
{
    CellRange result;
    result.columns = std::abs(this->from_column - this->to_column) + 1;
    result.rows = std::abs(this->from_row - this->to_row) + 1;
    result.origin_column = (this->from_column > this->to_column) ? this->to_column : this->from_column;
    result.origin_row = (this->from_row > this->to_row) ? this->to_row : this->from_row;
    return result;
}

/*!
 * @brief 選択行をクリップボード用の文字列にする
 * @return 複数行のときは各行の末尾に CR LF を付ける
 * @details 日本語版は 127 を '#' にし、NUL 以降を NUL で埋める。
 */
std::string ClipboardRows::text() const
{
    std::string text;
    const auto multi_row = this->rows.size() > 1;
    for (auto row : this->rows) {
#ifdef JP
        if (const auto nul_pos = row.find('\0'); nul_pos != std::string::npos) {
            std::fill(row.begin() + nul_pos, row.end(), '\0');
        }
#endif
        for (const auto c : row) {
            text.push_back(_((c == 127) ? '#' : c, c));
        }
        if (multi_row) {
            text.append("\r\n");
        }
    }
    return text;
}

/*!
 * @brief ボタンを押したマスを、選択の原点にする
 * @param column 押した桁
 * @param row 押した行
 * @details ドラッグの反転中かどうかは変えない。もう一度押すと、原点と最後のマスを新しい位置にする。次の移動が previous に出すのは、その新しいマスであり、すでに描いた範囲ではない。
 */
void CellSelection::begin(const int column, const int row)
{
    this->tracking = true;
    this->anchor_column = column;
    this->anchor_row = row;
    this->last_column = column;
    this->last_row = row;
}

/*!
 * @brief ボタンを押したまま動かしているか
 * @return 選択を始めているときは真
 */
bool CellSelection::is_tracking() const
{
    return this->tracking;
}

/*!
 * @brief 現在位置までを、反転する範囲にする
 * @param column 今の桁
 * @param row 今の行
 * @return 選択中でなければ空。previous は、すでに反転している範囲
 * @details 原点はボタンを押したマスのままにする。離した位置は、最後に動かしたマスになる。
 */
tl::optional<CellDrag> CellSelection::drag(const int column, const int row)
{
    if (!this->tracking) {
        return tl::nullopt;
    }

    CellDrag drag;
    if (this->painting) {
        drag.previous = CellSpan{ this->last_column, this->last_row, this->anchor_column, this->anchor_row }.range();
    } else {
        this->painting = true;
    }

    drag.next = CellSpan{ column, row, this->anchor_column, this->anchor_row }.range();
    this->last_column = column;
    this->last_row = row;
    return drag;
}

/*!
 * @brief 選択を終え、コピーする範囲を返す
 * @return 選択中でなければ空。範囲は最後に動かしたマスから原点まで
 */
tl::optional<CellRange> CellSelection::finish()
{
    if (!this->tracking) {
        return tl::nullopt;
    }

    const auto selected = CellSpan{ this->last_column, this->last_row, this->anchor_column, this->anchor_row }.range();
    this->tracking = false;
    this->painting = false;
    return selected;
}

/*!
 * @brief クライアント領域に入る桁数
 * @return 左右の余白を除き、タイル幅で割った値
 * @details 余白の方が広いときは、符号なしの減算として回り込む。
 */
int TermClientGrid::columns() const
{
    const auto span = static_cast<uint32_t>(this->client_width) - static_cast<uint32_t>(this->margin_left) - static_cast<uint32_t>(this->margin_right);
    return static_cast<int>(span / static_cast<uint32_t>(this->tile_width));
}

/*!
 * @brief クライアント領域に入る行数
 * @return 上下の余白を除き、タイル高さで割った値
 * @details 余白の方が広いときは、符号なしの減算として回り込む。
 */
int TermClientGrid::rows() const
{
    const auto span = static_cast<uint32_t>(this->client_height) - static_cast<uint32_t>(this->margin_top) - static_cast<uint32_t>(this->margin_bottom);
    return static_cast<int>(span / static_cast<uint32_t>(this->tile_height));
}

/*!
 * @brief 最小のクライアント幅
 * @return メインは 80 桁、サブは 20 桁。左右の余白を足す
 */
int TermMinimumClient::width() const
{
    const auto columns = this->main_window ? MAIN_TERM_MIN_COLS : 20;
    return columns * this->tile_width + this->margin_left + this->margin_right;
}

/*!
 * @brief 最小のクライアント高さ
 * @return メインは 24 行、サブは 3 行。上下の余白と、枠のための 1 画素を足す
 */
int TermMinimumClient::height() const
{
    const auto rows = this->main_window ? MAIN_TERM_MIN_ROWS : 3;
    return rows * this->tile_height + this->margin_top + this->margin_bottom + 1;
}

/*!
 * @brief WM_SIZE で行う処理を決める
 * @return 取り直し中、および最小化・最大化・復元以外は Ignore
 * @details 最小化はサブウィンドウを隠す。最大化と復元は、寸法を合わせたあとサブウィンドウを出す。
 */
WindowResizeStep WindowResize::step_for_size() const
{
    if (this->size_hack) {
        return WindowResizeStep::Ignore;
    }

    switch (this->size_kind) {
    case SIZE_MINIMIZED:
        return WindowResizeStep::HideSubwindows;
    case SIZE_MAXIMIZED:
    case SIZE_RESTORED:
        return WindowResizeStep::RefitAndShowSubwindows;
    }
    return WindowResizeStep::Ignore;
}

/*!
 * @brief リサイズメッセージで行う処理を決める
 * @return 端末かウィンドウが無いとき、および size_hack 中は Ignore
 * @details 位置変化は、サイズもビットコピーも変わらないときだけ Refit にする。サイズの種類は step_for_size() が決める。
 */
WindowResizeStep WindowResize::step() const
{
    if (!this->has_terminal || !this->has_window) {
        return WindowResizeStep::Ignore;
    }

    switch (this->message) {
    case WM_GETMINMAXINFO:
        return WindowResizeStep::ApplyMinimum;
    case WM_EXITSIZEMOVE:
        return WindowResizeStep::RefitAndResizeWindow;
    case WM_WINDOWPOSCHANGED:
        if (!this->size_hack && (this->position_flags & (SWP_NOCOPYBITS | SWP_NOSIZE)) == 0) {
            return WindowResizeStep::Refit;
        }
        return WindowResizeStep::Ignore;
    case WM_SIZE:
        return this->step_for_size();
    }
    return WindowResizeStep::Ignore;
}

/*!
 * @brief 非アクティブの BGM を止めるか再開するかを決める
 * @return 設定が無効なら Keep。アイコン化中の位置変化も Keep
 */
MusicFocus MusicFocusChange::effect() const
{
    if (!this->pause_when_inactive) {
        return MusicFocus::Keep;
    }

    switch (this->message) {
    case WM_ACTIVATEAPP:
        return this->activated ? MusicFocus::Resume : MusicFocus::Pause;
    case WM_WINDOWPOSCHANGING:
        return this->iconic ? MusicFocus::Keep : MusicFocus::Resume;
    }
    return MusicFocus::Keep;
}

/*!
 * @brief ゲームが始まっているかと、キャラクターがいるかを覚える
 * @param in_progress ゲームの開始後
 * @param generated キャラクターが作成済み
 */
GameWindowClose::GameWindowClose(const bool in_progress, const bool generated)
    : in_progress(in_progress)
    , generated(generated)
{
}

/*!
 * @brief メインウィンドウを閉じるときの動作を決める
 * @param save_allowed 今セーブできる
 * @return 直ちに終了する、断る、ゲームへ終了キーを渡す、のいずれか
 */
WindowCloseAction GameWindowClose::close(const bool save_allowed) const
{
    if (!this->in_progress || !this->generated) {
        return WindowCloseAction::QUIT_NOW;
    }
    if (!save_allowed) {
        return WindowCloseAction::REFUSE;
    }
    return WindowCloseAction::REQUEST_QUIT_KEY;
}

/*!
 * @brief セッション終了のときの動作を決める
 * @return キャラクターがいなければ直ちに終了し、いれば緊急セーブする
 */
SessionEndAction GameWindowClose::end_session() const
{
    if (!this->in_progress || !this->generated) {
        return SessionEndAction::QUIT_NOW;
    }
    return SessionEndAction::PANIC_SAVE;
}
