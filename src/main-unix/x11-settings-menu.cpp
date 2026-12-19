/*!
 * @file x11-settings-menu.cpp
 * @date 2026/12/19
 * @author Habu
 * @brief X11 版の設定のメニューの項目とキー操作の実装
 * @details X には依存しない。Windows では使わない
 */

#include "main-unix/x11-settings-menu.h"
#include "locale/language-switcher.h"
#include "main-unix/x11-settings.h"
#include "util/string-processor.h"
#include <algorithm>
#include <fmt/format.h>
#include <utility>

namespace {
/*!
 * @brief タイルの種類の、メニューに見せる名前を返す
 * @param graphics タイルの種類
 * @return 名前
 */
std::string graphics_label(X11Graphics graphics)
{
    switch (graphics) {
    case X11Graphics::NONE:
        return _("使わない", "none");
    case X11Graphics::ORIGINAL:
        return "8x8";
    case X11Graphics::ADAM_BOLT:
        return "16x16";
    case X11Graphics::ORIGINAL_TERRAIN:
        return "Original32";
    }

    return {};
}
}

/*!
 * @brief ターミナルの状態を受け取る
 * @param term_states ターミナルごとの名前・フォント・表示の有無
 * @details フォントの大きさや表示の有無が変わるたびに呼び、メニューの表示を今の状態に合わせる
 */
void X11SettingsMenu::update(const std::array<X11MenuTermState, MAX_TERM_DATA> &term_states)
{
    this->terms = term_states;
}

/*!
 * @brief フォントの種類を受け取る
 * @param use_truetype TrueType フォントを使っているなら true
 * @details 呼ぶと、フォントの種類を切り替える項目を先頭に見せる。種類を切り替えられないビルドでは呼ばない
 */
void X11SettingsMenu::set_font_type(bool use_truetype)
{
    this->uses_truetype = use_truetype;
}

/*!
 * @brief 共通のフォントを受け取る
 * @param name 共通のフォントの名前
 */
void X11SettingsMenu::set_common_font(std::string_view name)
{
    this->common_font = name;
}

/*!
 * @brief タイルと音の状態を受け取る
 * @param state タイルの種類・2 倍幅のタイル・マップの拡大・効果音・BGM の状態
 */
void X11SettingsMenu::set_media(const X11MenuMediaState &state)
{
    this->media = state;
}

/*!
 * @brief ターミナルのフォントの一覧のページを見せる
 * @param term_index フォントを選ぶターミナルの番号
 * @param font_names 一覧の項目
 * @param current 今のフォントにあたる項目。一覧にあれば (大文字と小文字は区別しない)、カーソルをそこに置く
 * @details 一覧の先頭には「共通のフォントを使う」を置く。ターミナルが共通のフォントを使っているときは、カーソルをそこに置く
 */
void X11SettingsMenu::show_font_list(int term_index, std::vector<std::string> font_names, std::string_view current)
{
    this->list_term_index = term_index;
    this->is_listing_common_font = false;
    this->open_list(std::move(font_names), current);
    if (this->terms[term_index].uses_common_font) {
        this->move_list_cursor(0);
    }
}

/*!
 * @brief 共通のフォントの一覧のページを見せる
 * @param font_names 一覧の項目
 * @param current 今のフォントにあたる項目。一覧にあれば (大文字と小文字は区別しない)、カーソルをそこに置く
 */
void X11SettingsMenu::show_common_font_list(std::vector<std::string> font_names, std::string_view current)
{
    this->is_listing_common_font = true;
    this->open_list(std::move(font_names), current);
}

/*!
 * @brief 一覧のページを開く
 * @param font_names 一覧の項目
 * @param current 今のフォントにあたる項目。一覧にあれば (大文字と小文字は区別しない)、カーソルをそこに置く
 */
void X11SettingsMenu::open_list(std::vector<std::string> font_names, std::string_view current)
{
    this->is_listing = true;
    this->fonts = std::move(font_names);
    this->list_top = 0;
    const auto offset = this->list_offset();
    const auto current_lower = str_tolower(current);
    const auto it = std::ranges::find_if(this->fonts, [&current_lower](const std::string &font) { return str_tolower(font) == current_lower; });
    this->move_list_cursor((it == this->fonts.end()) ? offset : static_cast<int>(std::distance(this->fonts.begin(), it)) + offset);
}

/*!
 * @brief 一覧のページの項目の数を返す
 * @return フォントの数。先頭に「共通のフォントを使う」を置くときは、それも数える
 */
int X11SettingsMenu::list_count() const
{
    return static_cast<int>(this->fonts.size()) + this->list_offset();
}

/*!
 * @brief 一覧のページで、フォントの前に置く項目の数を返す
 * @return ターミナルのフォントの一覧なら、先頭の「共通のフォントを使う」の 1。共通のフォントの一覧なら 0
 */
int X11SettingsMenu::list_offset() const
{
    return this->is_listing_common_font ? 0 : 1;
}

/*!
 * @brief 最後の行に見せる知らせを決める
 * @param text 知らせ。空なら何も見せない
 */
void X11SettingsMenu::set_message(std::string_view text)
{
    this->message = text;
}

/*!
 * @brief 開き直したときのために、メインのページの先頭に戻す
 */
void X11SettingsMenu::reset()
{
    this->cursor = 0;
    this->is_listing = false;
    this->is_listing_common_font = false;
    this->fonts.clear();
    this->message.clear();
}

/*!
 * @brief キー操作を受け取る
 * @param key キー
 * @return 呼び出し側にしてほしいこと
 * @details 知らせは、次のキー操作で消す
 */
X11MenuCommand X11SettingsMenu::handle_key(X11MenuKey key)
{
    this->message.clear();
    return this->is_listing ? this->handle_list_key(key) : this->handle_main_key(key);
}

/*!
 * @brief 描く行を作る
 * @return 上から順の行
 */
std::vector<X11MenuLine> X11SettingsMenu::render() const
{
    return this->is_listing ? this->render_list() : this->render_main();
}

/*!
 * @brief メインのページの項目を並べる
 * @return 上から順の項目。フォントの種類 (受け取ったとき)、共通のフォント、メインのウィンドウのフォント、サブウィンドウの表示の有無とフォント、
 * タイルの種類、2 倍幅のタイル、マップの拡大 (Original32 のタイルを描いているとき)、効果音、BGM
 */
std::vector<X11SettingsMenu::Item> X11SettingsMenu::items() const
{
    std::vector<Item> list;
    if (this->uses_truetype) {
        list.push_back({ ItemKind::FONT_TYPE, 0 });
    }

    list.push_back({ ItemKind::COMMON_FONT, 0 });

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (i > 0) {
            list.push_back({ ItemKind::VISIBILITY, i });
        }

        list.push_back({ ItemKind::FONT, i });
    }

    list.push_back({ ItemKind::GRAPHICS, 0 });
    list.push_back({ ItemKind::BIGTILE, 0 });
    // マップの拡大は Original32 のタイルを描いているときだけ効くので、ほかのとき (読み込めなかったときも) は見せない
    if (this->media.can_double_map) {
        list.push_back({ ItemKind::DOUBLE_MAP, 0 });
    }

    list.push_back({ ItemKind::SOUND, 0 });
    list.push_back({ ItemKind::MUSIC, 0 });
    list.push_back({ ItemKind::SAVE, 0 });
    list.push_back({ ItemKind::CLOSE, 0 });
    return list;
}

/*!
 * @brief メインのページの項目の文字列を作る
 * @param item 項目
 * @return 描く文字列
 */
std::string X11SettingsMenu::item_text(const Item &item) const
{
    switch (item.kind) {
    case ItemKind::FONT_TYPE:
        return fmt::format(_("フォントの種類: {}", "Font type: {}"), *this->uses_truetype ? "TrueType" : _("ビットマップ", "bitmap"));
    case ItemKind::FONT: {
        const auto &term = this->terms[item.term_index];
        return fmt::format(_("{:<10} フォント: {}{}", "{:<10} Font: {}{}"), term.title, term.uses_common_font ? _("(共通) ", "(common) ") : "", term.font);
    }
    case ItemKind::COMMON_FONT:
        return fmt::format(_("共通のフォント: {}", "Common font: {}"), this->common_font);
    case ItemKind::VISIBILITY: {
        const auto &term = this->terms[item.term_index];
        return fmt::format(_("{:<10} 表示: {}", "{:<10} Show: {}"), term.title, term.visible ? _("する", "yes") : _("しない", "no"));
    }
    case ItemKind::GRAPHICS:
        return fmt::format(_("タイル: {}", "Tiles: {}"), graphics_label(this->media.graphics));
    case ItemKind::BIGTILE:
        return fmt::format(_("2 倍幅のタイル: {}", "Double width tiles: {}"), this->media.bigtile ? _("使う", "yes") : _("使わない", "no"));
    case ItemKind::DOUBLE_MAP:
        return fmt::format(_("マップの拡大: {}", "Double the map: {}"), this->media.double_map_size ? _("する", "yes") : _("しない", "no"));
    case ItemKind::SOUND:
        return fmt::format(_("効果音: {}", "Sound effects: {}"), this->media.sound ? _("鳴らす", "on") : _("鳴らさない", "off"));
    case ItemKind::MUSIC:
        return fmt::format(_("BGM: {}", "Music: {}"), this->media.music ? _("鳴らす", "on") : _("鳴らさない", "off"));
    case ItemKind::SAVE:
        return _("今の状態を保存する", "Save the current settings");
    case ItemKind::CLOSE:
        return _("閉じる", "Close");
    }

    return {};
}

/*!
 * @brief メインのページのキー操作を受け取る
 * @param key キー
 * @return 呼び出し側にしてほしいこと
 */
X11MenuCommand X11SettingsMenu::handle_main_key(X11MenuKey key)
{
    const auto list = this->items();
    const auto last = static_cast<int>(list.size()) - 1;
    const auto &item = list[this->cursor];
    switch (key) {
    case X11MenuKey::UP:
        this->cursor = (this->cursor > 0) ? (this->cursor - 1) : last;
        return {};
    case X11MenuKey::DOWN:
        this->cursor = (this->cursor < last) ? (this->cursor + 1) : 0;
        return {};
    case X11MenuKey::HOME:
    case X11MenuKey::PAGE_UP:
        this->cursor = 0;
        return {};
    case X11MenuKey::END:
    case X11MenuKey::PAGE_DOWN:
        this->cursor = last;
        return {};
    case X11MenuKey::ESCAPE:
        return { .action = X11MenuAction::CLOSE };
    case X11MenuKey::LEFT:
    case X11MenuKey::RIGHT:
    case X11MenuKey::ENTER:
        break;
    }

    const auto step = (key == X11MenuKey::LEFT) ? -1 : 1;
    switch (item.kind) {
    case ItemKind::FONT_TYPE:
        return { .action = X11MenuAction::SWITCH_FONT_TYPE };
    case ItemKind::FONT:
        if (key == X11MenuKey::ENTER) {
            return { .action = X11MenuAction::LIST_FONTS, .term_index = item.term_index };
        }

        return { .action = X11MenuAction::RESIZE_FONT, .term_index = item.term_index, .step = step };
    case ItemKind::COMMON_FONT:
        if (key == X11MenuKey::ENTER) {
            return { .action = X11MenuAction::LIST_FONTS, .is_common_font = true };
        }

        return { .action = X11MenuAction::RESIZE_FONT, .is_common_font = true, .step = step };
    case ItemKind::VISIBILITY:
        return { .action = X11MenuAction::TOGGLE_WINDOW, .term_index = item.term_index };
    case ItemKind::GRAPHICS:
    case ItemKind::BIGTILE:
    case ItemKind::DOUBLE_MAP:
    case ItemKind::SOUND:
    case ItemKind::MUSIC:
        return this->handle_media_key(item.kind, step);
    case ItemKind::SAVE:
        return (key == X11MenuKey::ENTER) ? X11MenuCommand{ .action = X11MenuAction::SAVE } : X11MenuCommand{};
    case ItemKind::CLOSE:
        return (key == X11MenuKey::ENTER) ? X11MenuCommand{ .action = X11MenuAction::CLOSE } : X11MenuCommand{};
    }

    return {};
}

/*!
 * @brief タイルと音の項目で、←→ か Enter を押したときの指示を作る
 * @param kind 項目の種類
 * @param step ← なら -1、→ と Enter なら 1
 * @return 呼び出し側にしてほしいこと。マップを拡大している間は 2 倍幅のタイルをやめられないので、知らせだけを出す
 */
X11MenuCommand X11SettingsMenu::handle_media_key(ItemKind kind, int step)
{
    switch (kind) {
    case ItemKind::GRAPHICS:
        return { .action = X11MenuAction::SWITCH_GRAPHICS, .graphics = this->next_graphics(step) };
    case ItemKind::BIGTILE:
        if (this->media.bigtile && this->media.double_map_size && this->media.can_double_map) {
            this->message = _("マップを拡大している間は、2 倍幅のタイルをやめられません", "Double width tiles are needed while the map is doubled");
            return {};
        }

        return { .action = X11MenuAction::TOGGLE_BIGTILE };
    case ItemKind::DOUBLE_MAP:
        return { .action = X11MenuAction::TOGGLE_DOUBLE_MAP };
    case ItemKind::SOUND:
        return { .action = X11MenuAction::TOGGLE_SOUND };
    case ItemKind::MUSIC:
        return { .action = X11MenuAction::TOGGLE_MUSIC };
    default:
        return {};
    }
}

/*!
 * @brief 切り替える先のタイルの種類を決める
 * @param step 前の種類なら -1、次の種類なら 1
 * @return 今の種類の前か次の種類。端では反対の端に回る。Original32 のタイルを選べないビルドでは飛ばす。
 * 今の種類が選べる種類にないとき (選べないビルドで保存した Original32 を求めているときなど) は、どちらへ押しても「使わない」にする
 */
X11Graphics X11SettingsMenu::next_graphics(int step) const
{
    std::vector<X11Graphics> choices{ X11Graphics::NONE, X11Graphics::ORIGINAL, X11Graphics::ADAM_BOLT };
    if (this->media.can_use_original32) {
        choices.push_back(X11Graphics::ORIGINAL_TERRAIN);
    }

    const auto count = static_cast<int>(choices.size());
    const auto it = std::ranges::find(choices, this->media.graphics);
    if (it == choices.end()) {
        return X11Graphics::NONE;
    }

    const auto current = static_cast<int>(std::distance(choices.begin(), it));
    return choices[(current + step + count) % count];
}

/*!
 * @brief フォントの一覧のページのキー操作を受け取る
 * @param key キー
 * @return 呼び出し側にしてほしいこと。Enter で選んだフォントにし、Esc でメインのページに戻る
 */
X11MenuCommand X11SettingsMenu::handle_list_key(X11MenuKey key)
{
    switch (key) {
    case X11MenuKey::UP:
        this->move_list_cursor(this->list_cursor - 1);
        return {};
    case X11MenuKey::DOWN:
        this->move_list_cursor(this->list_cursor + 1);
        return {};
    case X11MenuKey::PAGE_UP:
        this->move_list_cursor(this->list_cursor - LIST_ROWS);
        return {};
    case X11MenuKey::PAGE_DOWN:
        this->move_list_cursor(this->list_cursor + LIST_ROWS);
        return {};
    case X11MenuKey::HOME:
        this->move_list_cursor(0);
        return {};
    case X11MenuKey::END:
        this->move_list_cursor(this->list_count() - 1);
        return {};
    case X11MenuKey::ESCAPE:
        this->is_listing = false;
        return {};
    case X11MenuKey::ENTER:
        this->is_listing = false;
        return this->chosen_font();
    case X11MenuKey::LEFT:
    case X11MenuKey::RIGHT:
        return {};
    }

    return {};
}

/*!
 * @brief 一覧のカーソルのある項目を選んだときの指示を作る
 * @return 「共通のフォントを使う」なら USE_COMMON_FONT、フォントなら CHOOSE_FONT。一覧が空なら何もしない
 */
X11MenuCommand X11SettingsMenu::chosen_font() const
{
    if ((this->list_offset() > 0) && (this->list_cursor == 0)) {
        return { .action = X11MenuAction::USE_COMMON_FONT, .term_index = this->list_term_index };
    }

    const auto index = this->list_cursor - this->list_offset();
    if ((index < 0) || (index >= static_cast<int>(this->fonts.size()))) {
        return {};
    }

    return { .action = X11MenuAction::CHOOSE_FONT, .term_index = this->list_term_index, .is_common_font = this->is_listing_common_font, .font_name = this->fonts[index] };
}

/*!
 * @brief 一覧のカーソルを動かし、カーソルが見える位置まで一覧を送る
 * @param position 動かす先。一覧の範囲に収める
 */
void X11SettingsMenu::move_list_cursor(int position)
{
    const auto last = std::max(this->list_count() - 1, 0);
    this->list_cursor = std::clamp(position, 0, last);
    if (this->list_cursor < this->list_top) {
        this->list_top = this->list_cursor;
    } else if (this->list_cursor >= this->list_top + LIST_ROWS) {
        this->list_top = this->list_cursor - LIST_ROWS + 1;
    }
}

/*!
 * @brief メインのページの行を作る
 * @return 操作の説明、項目、知らせの行
 */
std::vector<X11MenuLine> X11SettingsMenu::render_main() const
{
    std::vector<X11MenuLine> lines;
    lines.push_back({ _("↑↓: 選ぶ  ←→: 変える  Enter: 決める  Esc: 閉じる", "Up/Down: select  Left/Right: change  Enter: choose  Esc: close") });
    lines.push_back({});
    const auto list = this->items();
    for (int i = 0; i < static_cast<int>(list.size()); i++) {
        lines.push_back({ this->item_text(list[i]), i == this->cursor });
    }

    lines.push_back({});
    lines.push_back({ this->message });
    return lines;
}

/*!
 * @brief フォントの一覧のページの行を作る
 * @return 操作の説明、見えている範囲の項目、位置の行。項目の行の数は一覧の長さによらず LIST_ROWS にする
 */
std::vector<X11MenuLine> X11SettingsMenu::render_list() const
{
    std::vector<X11MenuLine> lines;
    const auto title = this->is_listing_common_font ? std::string(_("共通", "common")) : this->terms[this->list_term_index].title;
    lines.push_back({ fmt::format(_("{} のフォント  ↑↓: 選ぶ  Enter: 決める  Esc: 戻る", "Font of {}  Up/Down: select  Enter: choose  Esc: back"), title) });
    lines.push_back({});
    const auto count = this->list_count();
    const auto offset = this->list_offset();
    for (int i = this->list_top; i < this->list_top + LIST_ROWS; i++) {
        if (i >= count) {
            lines.push_back({});
            continue;
        }

        auto text = ((offset == 1) && (i == 0)) ? fmt::format(_("共通のフォントを使う ({})", "Use the common font ({})"), this->common_font) : this->fonts[i - offset];
        lines.push_back({ std::move(text), i == this->list_cursor });
    }

    lines.push_back({});
    lines.push_back({ (count > 0) ? fmt::format("{}/{}", this->list_cursor + 1, count) : std::string(_("フォントが見つかりません", "No fonts found")) });
    return lines;
}
