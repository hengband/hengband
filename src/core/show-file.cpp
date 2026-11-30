#include "core/show-file.h"
#include "core/asking-player.h"
#include "io/files-util.h"
#include "io/input-context.h"
#include "io/input-key-acceptor.h"
#include "locale/multibyte-char.h"
#include "main/sound-of-music.h"
#include "system/angband-exceptions.h"
#include "system/angband-system.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "util/angband-files.h"
#include "util/int-char-converter.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include <algorithm>
#include <fmt/format.h>
#include <sstream>
#include <string>
#include <string_view>

/*!
 * @brief ファイル内容の一行をコンソールに出力する
 * Display single line of on-line help file
 * @param str 出力する文字列
 * @param cy コンソールの行
 * @param shower 確認中
 * @details
 * <pre>
 * You can insert some special color tag to change text color.
 * Such as...
 * WHITETEXT [[[[y|SOME TEXT WHICH IS DISPLAYED IN YELLOW| WHITETEXT
 * A colored segment is between "[[[[y|" and the last "|".
 * You can use any single character in place of the "|".
 * </pre>
 * @todo 表示とそれ以外を分割する
 */
static void show_file_aux_line(std::string_view str, int cy, std::string_view shower)
{
    const auto lcstr = str_tolower(str);
    const std::string_view lcstr_view = lcstr;
    const byte textcolor = (!shower.empty() && !str_find(lcstr, shower)) ? TERM_L_DARK : TERM_WHITE;
    const byte focuscolor = TERM_YELLOW;

    int cx = 0;
    term_gotoxy(cx, cy);

    constexpr std::string_view tag_str = "[[[[";
    byte color = textcolor;
    char in_tag = '\0';
    for (size_t i = 0; i < str.length();) {
        // 強調する文字列とタグのうち、先に現れる方の手前までを書き出す (見つからなければ npos)
        const auto rest = str.substr(i);
        const auto showercol = shower.empty() ? std::string_view::npos : str_find_position(lcstr_view.substr(i), shower);
        const auto bracketcol = in_tag ? str_find_position(rest, in_tag) : str_find_position(rest, tag_str);
        const auto endcol = std::min({ rest.length(), showercol, bracketcol });

        const auto text = rest.substr(0, endcol);
        term_addstr(-1, color, text);
        cx += str_display_width(text);
        i += endcol;

        if (endcol == showercol) {
            const auto focused = str.substr(i, shower.length());
            term_addstr(-1, focuscolor, focused);
            cx += str_display_width(focused);
            i += focused.length();
            continue;
        }

        if (endcol != bracketcol) {
            continue;
        }

        if (in_tag) {
            i++;
            in_tag = '\0';
            color = textcolor;
            continue;
        }

        // 「[[[[」の後には色を表す文字と、区切りの文字が続く。どちらかが無ければタグとして扱わない
        i += tag_str.length();
        const auto tag_color = (i + 1 < str.length()) ? color_char_to_attr(str[i]) : TERM_COLOR{ 255 };
        if (tag_color == 255) {
            color = textcolor;
            term_addstr(-1, color, tag_str);
            cx += tag_str.length();
            continue;
        }

        color = tag_color;
        i++;
        in_tag = str[i];
        i++;
    }

    term_erase(cx, cy);
}

/*!
 * @brief ファイルを開けなかった旨のメッセージを作る
 * @param name_with_tag ファイル名の文字列 (「#タグ」が付いていれば取り除いて表示する)
 * @return メッセージ
 */
static std::string make_open_error_message(std::string_view name_with_tag)
{
    const auto name = str_split(name_with_tag, '#')[0];
    return fmt::format(_("'{}'をオープンできません。", "Cannot open '{}'."), name);
}

/*!
 * @brief ファイル内容をコンソールに出力する (ファイルが見つからない場合は例外を送出する)
 * @details 引数の意味は try_display() と同じ。
 * ユーザーが入力した名前のように見つからないことがあり得る場合は try_display() を使う。
 */
void FileDisplayer::display(bool show_version, std::string_view name_with_tag, int initial_line, uint32_t mode, std::string_view what)
{
    if (this->try_display(show_version, name_with_tag, initial_line, mode, what)) {
        return;
    }

    THROW_EXCEPTION(std::runtime_error, make_open_error_message(name_with_tag));
}

/*!
 * @brief ファイル内容をコンソールに出力する (ファイルが見つからない場合は何もしない)
 * Recursive file perusal.
 * @param show_version TRUEならばコンソール上にゲームのバージョンを表示する
 * @param name_with_tag ファイル名の文字列 (「#タグ」を付けるとその位置から表示する)
 * @param initial_line 表示の開始行
 * @param mode オプション
 * @param what 内容キャプションの文字列
 * @return ファイルを表示した場合はtrue、ファイルが見つからなかった場合はfalse
 * @details
 * <pre>
 * Process various special text in the input file, including
 * the "menu" structures used by the "help file" system.
 * </pre>
 * @todo 表示とそれ以外を分割する
 */
bool FileDisplayer::try_display(bool show_version, std::string_view name_with_tag, int initial_line, uint32_t mode, std::string_view what)
{
    TermCenteredOffsetSetter tcos(MAIN_TERM_MIN_COLS, tl::nullopt);

    const auto &[wid, hgt] = term_get_size();

    char hook[68][32]{};
    auto stripped_names = str_split(name_with_tag, '#');
    auto &name = stripped_names[0];
    auto tag = stripped_names.size() > 1 ? stripped_names[1] : "";
    std::filesystem::path path_reopen("");
    FILE *fff = nullptr;
    std::stringstream caption;
    if (!what.empty()) {
        caption << what;
        path_reopen = name;
        fff = angband_fopen(path_reopen, FileOpenMode::READ);
    }

    if (!fff) {
        caption.clear();
        caption << _("ヘルプ・ファイル'", "Help file '");
        caption << name << "'";
        path_reopen = path_build(ANGBAND_DIR_HELP, name);
        fff = angband_fopen(path_reopen, FileOpenMode::READ);
    }

    if (!fff) {
        caption.clear();
        caption << _("スポイラー・ファイル'", "Info file '");
        caption << name << "'";
        path_reopen = path_build(ANGBAND_DIR_INFO, name);
        fff = angband_fopen(path_reopen, FileOpenMode::READ);
    }

    if (!fff) {
        caption.clear();
        path_reopen = path_build(ANGBAND_DIR, name);
        caption << _("スポイラー・ファイル'", "Info file '");
        caption << name << "'";
        fff = angband_fopen(path_reopen, FileOpenMode::READ);
    }

    if (!fff) {
        return false;
    }

    const auto caption_str = caption.str();
    int skey;
    auto next = 0;
    auto back = 0;
    auto menu = false;
    auto reverse = initial_line < 0;
    auto line = initial_line;
    while (true) {
        auto line_str = angband_fgets(fff);
        if (!line_str) {
            break;
        }

        auto *const str = line_str->data();

        if (!line_str->starts_with("***** ")) {
            next++;
            continue;
        }

        if ((str[6] == '[') && isalpha(str[7])) {
            int k = str[7] - 'A';
            menu = true;
            if ((str[8] == ']') && (str[9] == ' ')) {
                angband_strcpy(hook[k], str + 10, sizeof(hook[k]));
            }

            continue;
        }

        if (str[6] != '<') {
            continue;
        }

        size_t len = strlen(str);
        if (str[len - 1] == '>') {
            str[len - 1] = '\0';
            if (!tag.empty() && streq(str + 7, tag)) {
                line = next;
            }
        }
    }

    auto size = next;
    int rows = hgt - 4;
    if (line == -1) {
        line = ((size - 1) / rows) * rows;
    }

    term_clear();

    std::string find;
    std::string finder_str;
    std::string shower;
    std::string shower_str;
    while (true) {
        if (line >= size - rows) {
            line = size - rows;
        }
        if (line < 0) {
            line = 0;
        }

        if (next > line) {
            angband_fclose(fff);
            fff = angband_fopen(path_reopen, FileOpenMode::READ);
            if (!fff) {
                THROW_EXCEPTION(std::runtime_error, make_open_error_message(name));
            }

            next = 0;
        }

        while (next < line) {
            const auto line_str = angband_fgets(fff);
            if (!line_str) {
                break;
            }
            if (line_str->starts_with("***** ")) {
                continue;
            }
            next++;
        }

        int row_count;
        for (row_count = 0; row_count < rows;) {
            if (!row_count) {
                line = next;
            }
            const auto line_str = angband_fgets(fff);
            if (!line_str) {
                break;
            }
            if (line_str->starts_with("***** ")) {
                continue;
            }
            next++;
            if (!find.empty() && !row_count) {
                const auto lc_str = str_tolower(*line_str);
                if (!str_find(lc_str, find)) {
                    continue;
                }
            }

            find.clear();
            show_file_aux_line(*line_str, row_count + 2, shower);
            row_count++;
        }

        while (row_count < rows) {
            term_erase(0, row_count + 2);
            row_count++;
        }

        if (!find.empty()) {
            bell();
            line = back;
            find.clear();
            continue;
        }

        if (show_version) {
            constexpr auto title = _("[{}, {}, {}/{}]", "[{}, {}, Line {}/{}]");
            const auto version = AngbandSystem::get_instance().build_version_expression(VersionExpression::FULL);
            prt(fmt::format(title, version, caption_str, line, size), 0, 0);
        } else {
            constexpr auto title = _("[{}, {}/{}]", "[{}, Line {}/{}]");
            prt(fmt::format(title, caption_str, line, size), 0, 0);
        }

        std::string_view key_guide;
        if (size <= rows) {
            key_guide = _("[キー:(?)ヘルプ (ESC)終了]", "[Press ESC to exit.]");
        } else {
#ifdef JP
            if (reverse) {
                key_guide = "[キー:(RET/スペース)↑ (-)↓ (?)ヘルプ (ESC)終了]";
            } else {
                key_guide = "[キー:(RET/スペース)↓ (-)↑ (?)ヘルプ (ESC)終了]";
            }
#else
            key_guide = "[Press Return, Space, -, =, /, |, or ESC to exit.]";
#endif
        }

        prt(key_guide, hgt - 1, 0);
        skey = input_special_key_with_context(InputKind::FILE_VIEW, key_guide);

        switch (skey) {
        case '?':
            if (name != _("jhelpinfo.txt", "helpinfo.txt")) {
                this->display(true, _("jhelpinfo.txt", "helpinfo.txt"), 0, mode);
            }

            break;
        case '=': {
            auto ask_result = input_string_on_row(_("強調: ", "Show: "), hgt - 1, 80, shower_str);
            if (!ask_result) {
                break;
            }

            shower_str = str_tolower(*ask_result);
            if (shower_str.empty()) {
                shower.clear();
                break;
            }

            shower = shower_str;
            break;
        }
        case '/':
        case KTRL('s'): {
            auto ask_result = input_string_on_row(_("検索: ", "Find: "), hgt - 1, 80, finder_str);
            if (!ask_result) {
                break;
            }

            finder_str = *ask_result;
            if (finder_str.empty()) {
                shower.clear();
                break;
            }

            find = finder_str;
            back = line;
            line = line + 1;
            finder_str = str_tolower(finder_str);
            shower = finder_str;
            break;
        }
        case '#': {
            std::string_view prompt = _("行: ", "Goto Line: ");
            constexpr auto initial_goto = "0";
            while (true) {
                const auto ask_result = input_string_on_row(prompt, hgt - 1, 10, initial_goto);
                if (!ask_result) {
                    break;
                }

                try {
                    line = std::stoi(*ask_result);
                    break;
                } catch (std::invalid_argument const &) {
                    prompt = _("数値を入力して下さい。", "Please input numeric value.");
                } catch (std::out_of_range const &) {
                    prompt = _("入力可能な数値の範囲を超えています。", "Input value overflows the maximum number.");
                }
            }

            break;
        }
        case SKEY_HOME:
            line = 0;
            break;
        case SKEY_END:
            line = ((size - 1) / rows) * rows;
            break;
        case '%': {
            std::string_view prompt = _("ファイル・ネーム: ", "Goto File: ");
            std::string initial_file(_("jhelp.hlp", "help.hlp"));
            while (true) {
                const auto ask_result = input_string_on_row(prompt, hgt - 1, 80, initial_file);
                if (!ask_result) {
                    break;
                }

                // 入力された名前のファイルが無いのは誤りではないので、例外にせず知らせて入力し直させる
                if (this->try_display(true, *ask_result, 0, mode)) {
                    if (this->is_terminated) {
                        skey = 'q';
                    }

                    break;
                }

                // 入力欄は見出しの直後から始まるため、見出しにファイル名を含めると名前が長いほど入力欄が狭くなる。
                // 名前は入力欄の初期値として残るので、見出しは最初の入力の見出し以下の長さの決まった文言にする
                prompt = _("見つかりません: ", "Not found: ");
                initial_file = *ask_result;
            }

            break;
        }
        case '-':
            line = line + (reverse ? rows : -rows);
            if (line < 0) {
                line = 0;
            }

            break;
        case SKEY_PGUP:
            line = line - rows;
            if (line < 0) {
                line = 0;
            }

            break;
        case '\n':
        case '\r':
            line = line + (reverse ? -1 : 1);
            if (line < 0) {
                line = 0;
            }

            break;
        case '8':
        case SKEY_UP:
            line--;
            if (line < 0) {
                line = 0;
            }

            break;
        case '2':
        case SKEY_DOWN:
            line++;
            break;
        case ' ':
            line = line + (reverse ? -rows : rows);
            if (line < 0) {
                line = 0;
            }

            break;
        case SKEY_PGDOWN:
            line = line + rows;
            break;
        default:
            break;
        }

        if (menu) {
            auto key = -1;
            if (!(skey & SKEY_MASK) && isalpha(skey)) {
                key = skey - 'A';
            }

            if ((key > -1) && hook[key][0]) {
                // リンク先が無いのはヘルプの誤りだが、異常終了はさせずに知らせて元のファイルの表示を続ける
                if (!this->try_display(true, hook[key], 0, mode)) {
                    const auto error_message = make_open_error_message(hook[key]);
                    prt(error_message, hgt - 1, 0);
                    (void)input_key_with_context(InputKind::ANY_KEY, error_message);
                } else if (this->is_terminated) {
                    skey = 'q';
                }
            }
        }

        if (skey == '|') {
            const auto xtmp = input_string(_("ファイル名: ", "File name: "), 80);
            if (!xtmp) {
                continue;
            }

            angband_fclose(fff);
            fff = angband_fopen(path_reopen, FileOpenMode::READ);
            const auto path_xtemp = path_build(ANGBAND_DIR_USER, *xtmp);
            auto ofs = open_ofstream(path_xtemp);
            if (!fff || !ofs) {
                msg_print(_("ファイルを開けません。", "Failed to open file."));
                msg_erase();
                skey = ESCAPE;
                break;
            }

            ofs << this->player_name << ": " << (!what.empty() ? what : caption_str) << '\n';
            while (true) {
                const auto line_str = angband_fgets(fff);
                if (!line_str) {
                    break;
                }

                ofs << *line_str << '\n';
            }

            angband_fclose(fff);
            ofs.close();
            if (!ofs) {
                // 次の描き直しでタイトルに上書きされないよう、キーを押すまで表示する
                msg_print(_("ファイル {} に書き込めませんでした。", "Failed to write file {}."), path_xtemp.string());
                msg_erase();
            }

            fff = angband_fopen(path_reopen, FileOpenMode::READ);
        }

        if ((skey == ESCAPE) || (skey == '<')) {
            break;
        }

        if (skey == KTRL('q')) {
            skey = 'q';
        }

        if (skey == 'q') {
            break;
        }
    }

    angband_fclose(fff);
    this->is_terminated = skey == 'q';
    return true;
}
