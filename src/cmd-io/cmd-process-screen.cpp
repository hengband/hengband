/*!
 * @brief 記念撮影のセーブとロード
 * @date 2020/04/22
 * @Author Hourier
 */

#include "cmd-io/cmd-process-screen.h"
#include "cmd-visual/cmd-draw.h"
#include "core/asking-player.h"
#include "core/visuals-reseter.h"
#include "io/files-util.h"
#include "io/input-context.h"
#include "locale/multibyte-char.h"
#include "system/angband-exceptions.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "util/angband-files.h"
#include "view/display-messages.h"
#include "view/display-symbol.h"
#include <algorithm>
#include <fmt/format.h>
#include <fmt/ostream.h>
#include <fstream>
#include <istream>
#include <string>
#include <string_view>
#include <tl/optional.hpp>

// Encode the screen colors
static char hack[17] = "dwsorgbuDWvyRGBU";

static concptr tags[4] = {
    "HEADER_START:",
    "HEADER_END:",
    "FOOTER_START:",
    "FOOTER_END:",
};
constexpr std::string_view html_head = "<html>\n<body text=\"#ffffff\" bgcolor=\"#000000\">\n<pre>";
constexpr std::string_view html_foot = "</pre>\n</body>\n</html>\n";

/*!
 * @brief 一時ファイルを読み込み、ファイルに書き出す
 * @param os 記念撮影ファイルの出力先
 * @param is 一時ファイルの入力のストリーム
 * @param num_tag タグ番号
 * @todo io/ 以下に移したいところだが、このファイルの行数も大したことがないので一旦保留
 */
static void read_temporary_file(std::ostream &os, std::istream &is, int num_tag)
{
    bool is_first_line = true;
    int next_tag = num_tag + 1;
    while (const auto buf = angband_fgets(is)) {
        if (is_first_line) {
            if (strncmp(buf->data(), tags[num_tag], strlen(tags[num_tag])) == 0) {
                is_first_line = false;
            }

            continue;
        }

        if (strncmp(buf->data(), tags[next_tag], strlen(tags[next_tag])) == 0) {
            break;
        }

        fmt::println(os, "{}", *buf);
    }
}

/*!
 * @brief 記念撮影を1行ダンプする
 * @param wid 幅
 * @param y 現在の行位置
 * @param os 記念撮影ファイルの出力先
 */
static void screen_dump_one_line(int wid, int y, std::ostream &os)
{
    uint8_t old_a = 0;
    TermCellSymbol cell{ 0, TermChar::from_byte(' ') };
    for (TERM_LEN x = 0; x < wid; x++) {
        cell = term_what_cell(x, y).value_or(cell);

        // 全角文字は左のマスで文字全体を書く
        if (cell.character.is_wide_trail()) {
            continue;
        }

        std::string_view ch = cell.character.view();
        switch (cell.character.front()) {
        case '&':
            ch = "&amp;";
            break;
        case '<':
            ch = "&lt;";
            break;
        case '>':
            ch = "&gt;";
            break;
#ifdef _WIN32
        case 0x1f:
            ch = ".";
            break;
        case 0x7f:
            ch = (cell.color == 0x09) ? "%" : "#";
            break;
#endif
        }

        const auto color = static_cast<uint8_t>(cell.color & 0x0F);
        if (((y == 0) && (x == 0)) || (color != old_a)) {
            int rv = angband_color_table[color][1];
            int gv = angband_color_table[color][2];
            int bv = angband_color_table[color][3];
            fmt::print(os, "{}<font color=\"#{:02x}{:02x}{:02x}\">", ((y == 0 && x == 0) ? "" : "</font>"), rv, gv, bv);
            old_a = color;
        }

        os << ch;
    }
}

/*!
 * @brief 記念撮影を行方向にスイープする
 * @param wid 幅
 * @param hgt 高さ
 * @param os 記念撮影ファイルの出力先
 */
static void screen_dump_lines(int wid, int hgt, std::ostream &os)
{
    for (TERM_LEN y = 0; y < hgt; y++) {
        if (y != 0) {
            os << '\n';
        }

        screen_dump_one_line(wid, y, os);
    }
}

/*!
 * @brief HTMLの記念撮影ファイルを開けたかを確かめる
 * @param os 記念撮影ファイルの出力先
 * @param path 保存先HTMLファイルのパス
 * @param need_message メッセージ表示の必要性
 * @return 開けたら true。開けず、need_message が false なら false
 * @details 開けず、need_message が true なら、開けなかったことを伝える例外を投げる。
 */
static bool check_screen_html_can_open(const std::ostream &os, const std::filesystem::path &path, bool need_message)
{
    if (os) {
        return true;
    }

    if (!need_message) {
        return false;
    }

    const auto &path_str = path.string();
    const auto mes = fmt::format(_("ファイル {} を開けませんでした。", "Failed to open file {}."), path_str);
    THROW_EXCEPTION(std::runtime_error, mes);
}

/*!
 * @brief 記念撮影ファイルを書き終えた結果を表示する
 * @param os 閉じた後の記念撮影ファイルの出力先
 * @param filename 記念撮影ファイルの名前
 */
static void print_screen_dump_result(const std::ostream &os, std::string_view filename)
{
    if (os) {
        msg_print(_("画面(記念撮影)をファイルに書き出しました。", "Screen dump saved."));
    } else {
        msg_print(_("ファイル {} に書き込めませんでした。", "Failed to write file {}."), filename);
    }

    msg_erase();
}

/*!
 * @brief HTMLヘッダを書き込む
 * @param tmp_ifs 一時ファイルの入力のストリーム (開けなかったら既定のヘッダを書く)
 * @param os 記念撮影ファイルの出力先
 */
static void write_html_header(std::ifstream &tmp_ifs, std::ostream &os)
{
    if (tmp_ifs.is_open()) {
        read_temporary_file(os, tmp_ifs, 0);
        return;
    }

    os << html_head;
}

/*!
 * @brief HTMLフッタを書き込む
 * @param tmp_ifs 一時ファイルの入力のストリーム (開けなかったら既定のフッタを書く)
 * @param os 記念撮影ファイルの出力先
 */
static void write_html_footer(std::ifstream &tmp_ifs, std::ostream &os)
{
    os << "</font>";
    if (!tmp_ifs.is_open()) {
        os << html_foot;
    } else {
        // ヘッダを読んだときに終端に達していることがあるので、状態を戻してから先頭に戻る
        tmp_ifs.clear();
        tmp_ifs.seekg(0);
        read_temporary_file(os, tmp_ifs, 2);
    }

    os << '\n';
}

void exe_cmd_save_screen_html(const std::filesystem::path &path, bool need_message)
{
    const auto &[wid, hgt] = term_get_size();
    auto ofs = open_ofstream(path);
    if (!check_screen_html_can_open(ofs, path, need_message)) {
        return;
    }

    if (need_message) {
        screen_save();
    }

    const auto path_prf = path_build(ANGBAND_DIR_USER, "htmldump.prf");
    auto tmp_ifs = open_ifstream(path_prf);
    write_html_header(tmp_ifs, ofs);
    screen_dump_lines(wid, hgt, ofs);
    write_html_footer(tmp_ifs, ofs);
    ofs.close();
    if (!need_message) {
        return;
    }

    print_screen_dump_result(ofs, path.string());
    screen_load();
}

/*!
 * @brief HTML方式で記念撮影する / Save a screen dump to a file
 * @param なし
 */
static void exe_cmd_save_screen_html_with_naming()
{
    const auto filename = input_string(_("ファイル名: ", "File name: "), 80, "screen.html");
    if (!filename) {
        return;
    }

    const auto path = path_build(ANGBAND_DIR_USER, *filename);
    msg_erase();
    exe_cmd_save_screen_html(path, true);
}

/*!
 * @brief 記念撮影の方式を問い合わせる
 * @param prompt 呼び出し元が表示した問い合わせ
 * @param html_dump HTMLダンプするか否か
 * @return ダンプするなら true、キャンセルなら false
 */
static bool ask_html_dump(std::string_view prompt, bool *html_dump)
{
    const auto c = input_key_with_context(InputKind::CONFIRM, prompt);
    if (c == 'Y' || c == 'y') {
        *html_dump = false;
        return true;
    }

    if (c == 'H' || c == 'h') {
        *html_dump = true;
        return true;
    }

    prt("", 0, 0);
    return false;
}

/*!
 * @brief ファイルへ書き込めない場合にエラーを表示する
 * @param os 記念撮影ファイルの出力先
 * @param filename 記念撮影ファイルの名前
 * @return ファイルへ書き込めるならTRUE、書き込めないならFALSE
 */
static bool check_screen_text_can_open(const std::ostream &os, const std::string_view filename)
{
    if (os) {
        return true;
    }

    msg_print(_("ファイル {} を開けませんでした。", "Failed to open file {}."), filename);
    msg_erase();
    return false;
}

/*!
 * @brief テキスト方式で記念撮影する
 * @param wid 幅
 * @param hgt 高さ
 * @todo どこかバグっていて、(恐らく初期化されていない)変な文字列まで出力される
 */
static void do_cmd_save_screen_text(int wid, int hgt)
{
    const auto path = path_build(ANGBAND_DIR_USER, "dump.txt");
    auto ofs = open_ofstream(path);
    if (!check_screen_text_can_open(ofs, path.string())) {
        return;
    }

    screen_save();
    for (TERM_LEN y = 0; y < hgt; y++) {
        std::string line;
        for (TERM_LEN x = 0; x < wid; x++) {
            const auto cell = term_what_cell(x, y);
            if (!cell) {
                continue;
            }

            // 全角文字は左のマスで文字全体を書く。NUL のマスがあればそこで行を終える
            const auto ch = cell->character.view();
            if (!ch.empty() && (ch.front() == '\0')) {
                break;
            }

            line.append(ch);
        }

        fmt::println(ofs, "{}", line);
    }

    ofs << '\n';
    TERM_COLOR color = 0;
    for (TERM_LEN y = 0; y < hgt; y++) {
        TERM_LEN x;
        char buf[1024]{};
        for (x = 0; x < wid; x++) {
            // 画面の外のマスは直前のマスの色にする
            if (const auto cell = term_what_cell(x, y)) {
                color = cell->color;
            }

            buf[x] = hack[color & 0x0F];
        }

        buf[x] = '\0';
        fmt::println(ofs, "{}", buf);
    }

    ofs << '\n';
    ofs.close();
    print_screen_dump_result(ofs, path.string());
    screen_load();
}

/*
 * Save a screen dump to a file
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void do_cmd_save_screen(PlayerType *player_ptr)
{
    constexpr auto prompt = _("記念撮影しますか？ [(y)es/(h)tml/(n)o] ", "Save screen dump? [(y)es/(h)tml/(n)o] ");
    prt(prompt, 0, 0);
    bool html_dump;
    if (!ask_html_dump(prompt, &html_dump)) {
        return;
    }

    const auto &[wid, hgt] = term_get_size();
    const GraphicsSuspender graphics_suspender(player_ptr);

    if (html_dump) {
        exe_cmd_save_screen_html_with_naming();
        do_cmd_redraw(player_ptr);
    } else {
        do_cmd_save_screen_text(wid, hgt);
    }
}

/*!
 * @brief 白文字だけ画面に描画する
 * @param is 記念撮影ファイルの入力のストリーム
 * @param wid 幅
 * @param hgt 高さ
 * @todo 目的は不明瞭
 * @return 区切りの空行まで読めて続きを読めるならtrue、ストリームの終端に達したらfalse
 */
static bool draw_white_characters(std::istream &is, int wid, int hgt)
{
    bool okay = true;
    for (TERM_LEN y = 0; okay; y++) {
        std::string buf;
        if (!std::getline(is, buf)) {
            okay = false;
        }

        if (buf.empty()) {
            break;
        }
        if (y >= hgt) {
            continue;
        }

        std::string_view line(buf);
        for (TERM_LEN x = 0; (x < wid) && !line.empty();) {
            // 全角文字は2マスに文字全体を書く
            const auto ch = mb_first_char(line);
            line.remove_prefix(ch.length());
            if (is_multibyte_char_at(ch)) {
                term_putstr(x, y, 2, TERM_WHITE, ch);
                x += 2;
                continue;
            }

            // 途中で切れた全角文字は、前半のバイトだけを置かずに空白にする
            term_draw(x, y, { TERM_WHITE, is_mb_char_lead(ch.front()) ? ' ' : ch.front() });
            x++;
        }
    }

    return okay;
}

/*!
 * @brief 白以外の文字を画面に描画する
 * @param is 記念撮影ファイルの入力のストリーム
 * @param wid 幅
 * @param hgt 高さ
 * @param okay 白文字の部分を読み終えて続きを読めるならtrue (draw_white_characters() の結果)
 * @todo 目的は不明瞭
 */
static void draw_colored_characters(std::istream &is, int wid, int hgt, bool okay)
{
    TermCellSymbol cell{ TERM_DARK, TermChar::from_byte(' ') };
    for (auto y = 0; okay; y++) {
        std::string buf;
        if (!std::getline(is, buf)) {
            okay = false;
        }

        if (buf.empty()) {
            break;
        }
        if (y >= hgt) {
            continue;
        }

        const auto len = std::min(std::ssize(buf), static_cast<std::ptrdiff_t>(wid));
        for (auto x = 0; x < len; x++) {
            cell = term_what_cell(x, y).value_or(cell);
            for (uint8_t i = 0; i < 16; i++) {
                if (hack[i] == buf[x]) {
                    cell.color = i;
                }
            }

            // 全角文字は左のマスの色で文字全体を書き直す
            if (cell.character.is_wide_lead()) {
                term_putstr(x, y, 2, cell.color, cell.character.view());
            } else if (!cell.character.is_wide_trail()) {
                term_draw(x, y, { cell.color, cell.character.front() });
            }
        }
    }
}

/*
 * @brief Load a screen dump from a file
 * @param なし
 */
void do_cmd_load_screen(void)
{
    const auto &[wid, hgt] = term_get_size();
    const auto path = path_build(ANGBAND_DIR_USER, "dump.txt");
    auto ifs = open_ifstream(path);
    if (!ifs) {
        const auto filename = path.string();
        msg_print(_("{} を開くことができませんでした。", "Failed to open {}."), filename);
        msg_erase();
        return;
    }

    screen_save();
    term_clear();
    bool okay = draw_white_characters(ifs, wid, hgt);
    draw_colored_characters(ifs, wid, hgt, okay);
    ifs.close();
    constexpr auto prompt = _("ファイルに書き出された画面(記念撮影)をロードしました。", "Screen dump loaded.");
    prt(prompt, 0, 0);
    flush();
    (void)input_key_with_context(InputKind::ANY_KEY, prompt);
    screen_load();
}
