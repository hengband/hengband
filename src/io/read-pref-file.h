#pragma once

#include "system/angband.h"
#include <filesystem>
#include <fmt/format.h>
#include <functional>
#include <ostream>
#include <string_view>
#include <utility>

constexpr std::string_view auto_dump_header = "# vvvvvvv== {} ==vvvvvvv";
constexpr std::string_view auto_dump_footer = "# ^^^^^^^== {} ==^^^^^^^";

class PlayerType;
constexpr errr PREF_EXPRESSION_ERROR = 2;
errr check_autopick_file_conditions(PlayerType *player_ptr, std::string_view name);
errr process_pref_file(PlayerType *player_ptr, std::string_view name, bool only_user_dir = false);
errr process_autopick_file(PlayerType *player_ptr, std::string_view name);
errr process_histpref_file(PlayerType *player_ptr, std::string_view name);
bool read_histpref(PlayerType *player_ptr);

void load_all_pref_files(PlayerType *player_ptr);

/*!
 * @brief 設定ファイル (prf) の自動書き出しの部分に書く
 * @details 書いた行数を数え、write_auto_dump() がフッタに書く。
 */
class AutoDumpWriter {
public:
    AutoDumpWriter(const AutoDumpWriter &) = delete;
    AutoDumpWriter(AutoDumpWriter &&) = delete;
    AutoDumpWriter &operator=(const AutoDumpWriter &) = delete;
    AutoDumpWriter &operator=(AutoDumpWriter &&) = delete;

    void print(std::string_view str);
    template <typename... Args>
    void print(fmt::format_string<Args...> fmt, Args &&...args)
    {
        this->print(fmt::format(fmt, std::forward<Args>(args)...));
    }

private:
    friend bool write_auto_dump(const std::filesystem::path &path, std::string_view mark, const std::function<void(AutoDumpWriter &)> &write);
    explicit AutoDumpWriter(std::ostream &os);
    void print_warning();

    std::ostream &stream;
    int line_num = 0; //!< ヘッダとフッタの目印の行を除いて書いた行数
};

[[nodiscard]] bool write_auto_dump(const std::filesystem::path &path, std::string_view mark, const std::function<void(AutoDumpWriter &)> &write);
