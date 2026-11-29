#pragma once
/*!
 * @file main-win-ini-file.h
 * @brief Windows版の ini ファイルを UTF-16LE にする処理のヘッダ
 */

#include "io/temp-file.h"
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <utility>
#define NOMINMAX
#include <windows.h>

#ifdef JP
//! ini を UTF-16LE にした結果
struct PreparedIniFile {
    PreparedIniFile() = default;
    explicit PreparedIniFile(bool is_utf16, std::unique_ptr<TempFile> reading_copy = nullptr)
        : is_utf16(is_utf16)
        , reading_copy(std::move(reading_copy))
    {
    }

    PreparedIniFile(const PreparedIniFile &) = delete;
    PreparedIniFile(PreparedIniFile &&) = default;
    PreparedIniFile &operator=(const PreparedIniFile &) = delete;
    PreparedIniFile &operator=(PreparedIniFile &&) = default;

    bool is_utf16 = false; //!< ini が UTF-16LE になっていれば true
    std::unique_ptr<TempFile> reading_copy; //!< UTF-16LE にできなかった ini を読むための、一時フォルダの写し (無ければ nullptr。消えるときに写しも消す)
};

tl::optional<std::string> read_ini_bytes(const std::filesystem::path &path);
tl::optional<std::wstring> decode_ini_text(std::string_view text, UINT code_page, DWORD flags);
bool write_utf16_ini_file(const std::filesystem::path &path, std::wstring_view wide);
bool replace_with_utf16_ini_file(const std::filesystem::path &path, std::wstring_view wide);
std::unique_ptr<TempFile> make_ini_reading_copy(std::wstring_view wide);
PreparedIniFile prepare_utf16_ini_file(const std::filesystem::path &path);
#endif
