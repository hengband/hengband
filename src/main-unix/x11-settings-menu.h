/*!
 * @file x11-settings-menu.h
 * @date 2026/12/19
 * @author Habu
 * @brief X11 版の設定のメニューの項目とキー操作
 * @details X には依存しない。描画とメニューのウィンドウは main-x11.cpp が受け持つ。Windows では使わない
 */

#pragma once

#include "system/gamevalue.h"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <vector>

enum class X11Graphics : uint8_t;

//! メニューで扱うキー
enum class X11MenuKey : uint8_t {
    UP,
    DOWN,
    LEFT,
    RIGHT,
    PAGE_UP,
    PAGE_DOWN,
    HOME,
    END,
    ENTER,
    ESCAPE,
};

//! メニューの操作で、呼び出し側にしてほしいこと
enum class X11MenuAction : uint8_t {
    NONE, //!< 何もしない (カーソルを動かしただけなど)。描き直す
    CLOSE, //!< メニューを閉じる
    LIST_FONTS, //!< フォントの一覧を作り、show_font_list() で見せる
    RESIZE_FONT, //!< フォントを一段大きく・小さくする
    TOGGLE_WINDOW, //!< サブウィンドウの表示と非表示を切り替える
    CHOOSE_FONT, //!< 一覧で選んだフォントにする
    SAVE, //!< 今の状態を設定ファイルに保存する
    SWITCH_FONT_TYPE, //!< フォントの種類 (TrueType かビットマップか) を切り替える
    USE_COMMON_FONT, //!< フォントの一覧で「共通のフォントを使う」を選んだ
    SWITCH_GRAPHICS, //!< タイルの種類を切り替える
    TOGGLE_BIGTILE, //!< 2 倍幅のタイルを使うかを切り替える
    TOGGLE_DOUBLE_MAP, //!< Original32 のタイルでマップを拡大するかを切り替える
    TOGGLE_SOUND, //!< 効果音を鳴らすかを切り替える
    TOGGLE_MUSIC, //!< BGM を鳴らすかを切り替える
};

//! メニューの操作の結果
struct X11MenuCommand {
    X11MenuAction action = X11MenuAction::NONE;
    int term_index = 0; //!< 対象のターミナルの番号
    bool is_common_font = false; //!< 共通のフォントが対象か (RESIZE_FONT・LIST_FONTS・CHOOSE_FONT)。true なら term_index は使わない
    int step = 0; //!< RESIZE_FONT のとき、大きくするなら 1、小さくするなら -1
    std::string font_name{}; //!< CHOOSE_FONT のとき、一覧で選んだ項目
    X11Graphics graphics{}; //!< SWITCH_GRAPHICS のとき、切り替える先のタイルの種類
};

//! メニューに見せるターミナルの状態
struct X11MenuTermState {
    std::string title; //!< ウィンドウの名前
    std::string font; //!< 今のフォントの名前
    bool visible = false; //!< 表示しているか
    bool uses_common_font = false; //!< 共通のフォントを使っているか

    bool operator==(const X11MenuTermState &) const = default;
};

//! メニューに見せるタイルと音の状態
struct X11MenuMediaState {
    X11Graphics graphics{}; //!< 求めているタイルの種類 (起動時に読めなかったときも、求めた種類)
    bool can_use_original32 = false; //!< Original32 のタイルを選べるビルドか
    bool can_double_map = false; //!< マップを拡大できるか (Original32 のタイルを読み込んで描いているか)
    bool bigtile = false; //!< 2 倍幅のタイルを使っているか
    bool double_map_size = false; //!< Original32 のタイルでマップを拡大しているか
    bool sound = false; //!< 効果音を鳴らすよう求めているか (起動時に鳴らせなかったときも、求めた値)
    bool music = false; //!< BGM を鳴らすか
};

//! メニューに描く 1 行
struct X11MenuLine {
    std::string text; //!< 描く文字列
    bool selected = false; //!< カーソルのある行か
};

/*!
 * @brief 設定のメニューの項目とカーソルを持ち、キー操作を呼び出し側への指示に変える
 * @details 項目は、フォントの種類 (切り替えられるビルドのとき)・共通のフォント・ターミナルごとのフォント
 * (Enter で一覧から選ぶ、←→ で大きさを変える)・サブウィンドウの表示と非表示・タイルの種類・2 倍幅のタイル・
 * マップの拡大 (Original32 のタイルのとき)・効果音・BGM・今の状態の保存・閉じる。
 * フォントの一覧のページでは、一覧から 1 つ選ぶ。ターミナルのフォントの一覧では、先頭で共通のフォントを使うことも選べる
 */
class X11SettingsMenu {
public:
    //! 一覧のページで、一度に見せる項目の数
    static constexpr int LIST_ROWS = 20;

    X11SettingsMenu() = default;

    void update(const std::array<X11MenuTermState, MAX_TERM_DATA> &term_states);
    void set_font_type(bool use_truetype);
    void set_common_font(std::string_view name);
    void set_media(const X11MenuMediaState &state);
    void show_font_list(int term_index, std::vector<std::string> font_names, std::string_view current);
    void show_common_font_list(std::vector<std::string> font_names, std::string_view current);
    void set_message(std::string_view text);
    void reset();
    X11MenuCommand handle_key(X11MenuKey key);
    std::vector<X11MenuLine> render() const;

private:
    //! メインのページの項目の種類
    enum class ItemKind : uint8_t {
        FONT_TYPE,
        COMMON_FONT,
        FONT,
        VISIBILITY,
        GRAPHICS,
        BIGTILE,
        DOUBLE_MAP,
        SOUND,
        MUSIC,
        SAVE,
        CLOSE,
    };

    //! メインのページの項目
    struct Item {
        ItemKind kind;
        int term_index;
    };

    std::array<X11MenuTermState, MAX_TERM_DATA> terms{};
    tl::optional<bool> uses_truetype{}; //!< TrueType フォントを使っているか。種類を切り替えられないビルドでは空
    std::string common_font{}; //!< 共通のフォントの名前
    X11MenuMediaState media{}; //!< タイルと音の状態
    int cursor = 0; //!< メインのページのカーソルの位置
    bool is_listing = false; //!< フォントの一覧のページを見せているか
    int list_term_index = 0; //!< 一覧で選ぶフォントのターミナル
    bool is_listing_common_font = false; //!< 一覧で共通のフォントを選んでいるか
    std::vector<std::string> fonts{}; //!< 一覧の項目
    int list_cursor = 0; //!< 一覧のカーソルの位置
    int list_top = 0; //!< 一覧の先頭に見せる項目
    std::string message{}; //!< 最後の行に見せる知らせ

    std::vector<Item> items() const;
    std::string item_text(const Item &item) const;
    X11MenuCommand handle_main_key(X11MenuKey key);
    X11MenuCommand handle_media_key(ItemKind kind, int step);
    X11Graphics next_graphics(int step) const;
    X11MenuCommand handle_list_key(X11MenuKey key);
    X11MenuCommand chosen_font() const;
    void open_list(std::vector<std::string> font_names, std::string_view current);
    int list_count() const;
    int list_offset() const;
    void move_list_cursor(int position);
    std::vector<X11MenuLine> render_main() const;
    std::vector<X11MenuLine> render_list() const;
};
