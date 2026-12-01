#include "io-dump/dump-remover.h"
#include "io/read-pref-file.h"
#include "util/angband-files.h"
#include "view/display-messages.h"
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

/*!
 * @brief 設定ファイルから、前回の自動書き出しの部分を消す
 * @param orig_file 消去を行うファイル名
 * @param auto_dump_mark 出力するヘッダマーク
 * @return 消せたか、消す部分が無ければ true。書き戻すために開けなかったか書き込めなかったら、その旨を表示して false
 */
bool remove_auto_dump(const std::filesystem::path &orig_file, std::string_view auto_dump_mark)
{
    bool between_mark = false;
    bool changed = false;
    int line_num = 0;
    std::streampos header_location{};

    const auto header_mark_str = fmt::format(auto_dump_header, auto_dump_mark);
    const auto footer_mark_str = fmt::format(auto_dump_footer, auto_dump_mark);
    size_t mark_len = footer_mark_str.length();

    auto ifs = open_ifstream(orig_file);
    if (!ifs) {
        return true;
    }

    // 書き戻す行 (自動で書き出した部分を除いたもの)
    std::vector<std::string> kept_lines;
    while (true) {
        auto buf = angband_fgets(ifs);
        if (!buf) {
            if (between_mark) {
                // 終端に達した失敗の状態を戻してから、見出しの次の行に戻る
                ifs.clear();
                ifs.seekg(header_location);
                between_mark = false;
                continue;
            } else {
                break;
            }
        }

        if (!between_mark) {
            if (!strcmp(buf->data(), header_mark_str.data())) {
                header_location = ifs.tellg();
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
                ifs.seekg(header_location);
            }

            between_mark = false;
            continue;
        }

        line_num++;
    }

    ifs.close();
    if (!changed) {
        return true;
    }

    // 読み取り専用のファイル等で開けなかった場合は書き戻さない (元のファイルは変更されない)
    auto ofs = open_ofstream(orig_file);
    if (!ofs) {
        msg_print(_("{} を開くことができませんでした。", "Failed to open {}."), orig_file.string());
        msg_erase();
        return false;
    }

    for (const auto &line : kept_lines) {
        ofs << line << '\n';
    }

    ofs.close();
    if (!ofs) {
        msg_print(_("ファイル {} に書き込めませんでした。", "Failed to write file {}."), orig_file.string());
        msg_erase();
        return false;
    }

    return true;
}
