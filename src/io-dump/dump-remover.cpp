#include "io-dump/dump-remover.h"
#include "io/read-pref-file.h"
#include "util/angband-files.h"
#include "view/display-messages.h"
#include <fmt/format.h>
#include <string>
#include <utility>
#include <vector>

/*!
 * @brief prefファイルを選択して処理する /
 * Ask for a "user pref line" and process it
 * @brief prf出力内容を消去する /
 * Remove old lines automatically generated before.
 * @param orig_file 消去を行うファイル名
 * @param auto_dump_mark 出力するヘッダマーク
 */
void remove_auto_dump(const std::filesystem::path &orig_file, std::string_view auto_dump_mark)
{
    bool between_mark = false;
    bool changed = false;
    int line_num = 0;
    long header_location = 0;

    const auto header_mark_str = fmt::format(auto_dump_header, auto_dump_mark);
    const auto footer_mark_str = fmt::format(auto_dump_footer, auto_dump_mark);
    size_t mark_len = footer_mark_str.length();

    FILE *orig_fff;
    orig_fff = angband_fopen(orig_file, FileOpenMode::READ);
    if (!orig_fff) {
        return;
    }

    // 書き戻す行 (自動で書き出した部分を除いたもの)
    std::vector<std::string> kept_lines;
    while (true) {
        auto buf = angband_fgets(orig_fff);
        if (!buf) {
            if (between_mark) {
                fseek(orig_fff, header_location, SEEK_SET);
                between_mark = false;
                continue;
            } else {
                break;
            }
        }

        if (!between_mark) {
            if (!strcmp(buf->data(), header_mark_str.data())) {
                header_location = ftell(orig_fff);
                line_num = 0;
                between_mark = true;
                changed = true;
            } else {
                kept_lines.push_back(std::move(*buf));
            }

            continue;
        }

        if (!strncmp(buf->data(), footer_mark_str.data(), mark_len)) {
            int tmp;
            if (!sscanf(buf->data() + mark_len, " (%d)", &tmp) || tmp != line_num) {
                fseek(orig_fff, header_location, SEEK_SET);
            }

            between_mark = false;
            continue;
        }

        line_num++;
    }

    angband_fclose(orig_fff);
    if (!changed) {
        return;
    }

    // 読み取り専用のファイル等で開けなかった場合は書き戻さない (元のファイルは変更されない)
    auto ofs = open_ofstream(orig_file);
    if (!ofs) {
        return;
    }

    for (const auto &line : kept_lines) {
        ofs << line << '\n';
    }

    ofs.close();
    if (!ofs) {
        msg_print(_("ファイル {} に書き込めませんでした。", "Failed to write file {}."), orig_file.string());
        msg_erase();
    }
}
