#pragma once
/*!
 * @file main-win-wndproc-decision.h
 * @date 2026/12/12
 * @author Hourier
 * @brief ウィンドウ手続きの、ウィンドウを使わない判定
 * @details
 * windows.h はここには置かない。キー入力、選択範囲、寸法、リサイズ、ウィンドウを閉じる判断を決める。
 * ドラッグ中の選択は CellSelection が持つ。
 * メッセージの送信、再描画、クリップボードへの書き込み、終了と緊急セーブの実行は呼び出し側に残す。
 */

#include <string>
#include <tl/optional.hpp>
#include <vector>

//! 特殊キーを、マクロ用のキー列にする材料
struct SpecialKeyChord {
    bool control = false;
    bool shift = false;
    bool alt = false;
    bool special = false;
    int virtual_key = 0;
    bool extended = false;
    int scan_code = 0;

    //! 積むキーと、続く WM_CHAR を捨てるか
    struct Keys {
        bool consumed = false;
        bool drop_next_character = false;
        std::vector<int> codes;
    };

    Keys keys() const;
};

//! UTF-16 の 1 単位を、内部の文字へ渡すかどうか
struct Utf16KeyUnit {
    enum class Action {
        Drop,
        Hold,
        Encode,
    };

    Action action = Action::Drop;
    bool pair = false;
    char16_t first = 0;
    char16_t second = 0;
};

//! サロゲートペアの上位を、次の WM_CHAR まで覚えておく
struct Utf16KeyDecoder {
    char16_t pending_high = 0;

    Utf16KeyUnit take(char16_t unit, bool drop);
};

//! マウス座標を、ターミナルのマスへ落とす
struct CellHit {
    int pixel = 0;
    int tile_size = 0;
    int cell_count = 0;

    int cell() const;
};

//! 選択範囲。原点は左上、大きさは両端を含む
struct CellRange {
    int origin_column = 0;
    int origin_row = 0;
    int columns = 0;
    int rows = 0;
};

//! ドラッグの始点と現在位置
struct CellSpan {
    int from_column = 0;
    int from_row = 0;
    int to_column = 0;
    int to_row = 0;

    CellRange range() const;
};

//! 選択した行を、クリップボードへ渡す前の文字列にする
struct ClipboardRows {
    std::vector<std::string> rows;

    std::string text() const;
};

//! ドラッグで反転する範囲。previous が空なら、まだ反転していない
struct CellDrag {
    tl::optional<CellRange> previous;
    CellRange next;
};

//! マウスでドラッグしている選択範囲。ボタンを押したマスが原点のまま残る
class CellSelection {
public:
    //! 選択していない状態にする
    CellSelection() = default;

    void begin(int column, int row);
    bool is_tracking() const;
    tl::optional<CellDrag> drag(int column, int row);
    tl::optional<CellRange> finish();

private:
    bool tracking = false;
    bool painting = false;
    int anchor_column = 0;
    int anchor_row = 0;
    int last_column = 0;
    int last_row = 0;
};

//! クライアント領域の画素から、ターミナルの桁数と行数を求める
struct TermClientGrid {
    int client_width = 0;
    int client_height = 0;
    int margin_left = 0;
    int margin_right = 0;
    int margin_top = 0;
    int margin_bottom = 0;
    int tile_width = 0;
    int tile_height = 0;

    int columns() const;
    int rows() const;
};

//! リサイズできる最小のクライアント寸法
struct TermMinimumClient {
    bool main_window = false;
    int tile_width = 0;
    int tile_height = 0;
    int margin_left = 0;
    int margin_right = 0;
    int margin_top = 0;
    int margin_bottom = 0;

    int width() const;
    int height() const;
};

//! リサイズのメッセージを、手続きが行う処理に分ける
enum class WindowResizeStep {
    Ignore,
    ApplyMinimum,
    RefitAndResizeWindow,
    Refit,
    HideSubwindows,
    RefitAndShowSubwindows,
};

//! リサイズメッセージの判定材料。message はウィンドウメッセージの番号
struct WindowResize {
    bool has_terminal = false;
    bool has_window = false;
    bool size_hack = false;
    int message = 0;
    int size_kind = 0;
    unsigned position_flags = 0;

    WindowResizeStep step() const;

private:
    WindowResizeStep step_for_size() const;
};

//! 非アクティブのときに BGM を止めるか
enum class MusicFocus {
    Keep,
    Resume,
    Pause,
};

//! アクティブ変化の判定材料。message はウィンドウメッセージの番号
struct MusicFocusChange {
    bool pause_when_inactive = false;
    int message = 0;
    bool activated = false;
    bool iconic = false;

    MusicFocus effect() const;
};

//! メインウィンドウを閉じるときの動作
enum class WindowCloseAction {
    QUIT_NOW,
    REFUSE,
    REQUEST_QUIT_KEY,
};

//! セッション終了のときの動作
enum class SessionEndAction {
    QUIT_NOW,
    PANIC_SAVE,
};

//! ゲームの進行状況から、閉じるときの動作を決める
class GameWindowClose {
public:
    GameWindowClose(bool in_progress, bool generated);

    WindowCloseAction close(bool save_allowed) const;
    SessionEndAction end_session() const;

private:
    bool in_progress;
    bool generated;
};
