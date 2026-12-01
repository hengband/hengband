#include "io-dump/dump-remover.h"
#include "io/read-pref-file.h"
#include "util/angband-files.h"
#include "view/display-messages.h"
#include <algorithm>
#include <charconv>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tl/optional.hpp>
#include <utility>
#include <vector>

namespace {
/*!
 * @brief 前回の自動書き出しの部分のフッタを探す
 * @param lines 設定ファイルの行
 * @param header_index ヘッダの行の位置
 * @param footer_mark フッタの目印
 * @return フッタの行の位置。フッタが無いか、フッタに書いた行数がヘッダとの間の行数と合わなければ nullopt
 * @details 最初に見つけたフッタの行数が合わなければ、その先は探さない。
 */
tl::optional<size_t> find_auto_dump_footer(const std::vector<std::string> &lines, size_t header_index, std::string_view footer_mark)
{
    for (auto i = header_index + 1; i < lines.size(); i++) {
        std::string_view line = lines[i];
        if (!line.starts_with(footer_mark)) {
            continue;
        }

        // フッタの目印の後ろは「 (行数)」。以前の sscanf(" (%d)") と同じく、'(' の前と後の空白と、数の前の '+' は読み飛ばす
        const auto skip_spaces = [&line] { line.remove_prefix(std::min(line.find_first_not_of(" \t\n\v\f\r"), line.length())); };
        line.remove_prefix(footer_mark.length());
        skip_spaces();
        if (!line.starts_with('(')) {
            return tl::nullopt;
        }

        line.remove_prefix(1);
        skip_spaces();
        if (line.starts_with('+')) {
            line.remove_prefix(1);
        }

        size_t line_num = 0;
        const auto result = std::from_chars(line.data(), line.data() + line.length(), line_num);
        if ((result.ec != std::errc{}) || (line_num != i - header_index - 1)) {
            return tl::nullopt;
        }

        return i;
    }

    return tl::nullopt;
}
}

/*!
 * @brief 設定ファイルから、前回の自動書き出しの部分を消す
 * @param orig_file 消去を行うファイル名
 * @param auto_dump_mark 出力するヘッダマーク
 * @return 消せたか、消す部分が無ければ true。ファイルがあるのに読めなかったか、書き戻すために開けなかったか書き込めなかったら、その旨を表示して false
 * @details 前回の部分が壊れていれば (フッタが無い、フッタの行数が合わない)、ヘッダの行も含めて利用者の行として残す。
 */
bool remove_auto_dump(const std::filesystem::path &orig_file, std::string_view auto_dump_mark)
{
    auto ifs = open_ifstream(orig_file);
    if (!ifs) {
        // 無ければ消す部分も無い。あるのに読めなければ、前回の部分を残したまま追記して同じ目印の部分が 2 つにならないよう、失敗にする
        std::error_code ec;
        if (!std::filesystem::exists(path_parse(orig_file), ec) && !ec) {
            return true;
        }

        msg_print(_("{} を開くことができませんでした。", "Failed to open {}."), orig_file.string());
        msg_erase();
        return false;
    }

    std::vector<std::string> lines;
    while (auto line = angband_fgets(ifs)) {
        lines.push_back(std::move(*line));
    }

    ifs.close();
    const auto header_mark_str = fmt::format(auto_dump_header, auto_dump_mark);
    const auto footer_mark_str = fmt::format(auto_dump_footer, auto_dump_mark);

    // 書き戻す行 (自動で書き出した部分を除いたもの)
    std::vector<std::string> kept_lines;
    auto changed = false;
    for (size_t i = 0; i < lines.size(); i++) {
        // 壊れた部分は、利用者が手で書いた行かもしれないので、ヘッダの行から残す
        const auto footer_index = (lines[i] == header_mark_str) ? find_auto_dump_footer(lines, i, footer_mark_str) : tl::nullopt;
        if (!footer_index) {
            kept_lines.push_back(std::move(lines[i]));
            continue;
        }

        changed = true;
        i = *footer_index;
    }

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
