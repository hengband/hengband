/*!
 * @brief Windows 版の ini ファイルの文字コード変換のテスト
 * @details 日本語版の Windows だけで実行する。save_prefs / load_prefs はウィンドウと
 * プロファイル API に依存するので、ここでは呼ばない。
 */

#if defined(_WIN32) && defined(JP)

#include "main-win/main-win-bg.h"
#include "main-win/main-win-initialization.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-utils.h"
#include "term/gameterm.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

// 設定の読み書きのオブジェクトは main-win.cpp にある。テストは main-win.cpp をリンクしないので、
// この翻訳単位をリンクできるよう同じ定義を置く。save_prefs / load_prefs 自体はテストしない。
[[maybe_unused]] term_data data[MAX_TERM_DATA]{};
[[maybe_unused]] POINT normsize{};
[[maybe_unused]] bool win_maximized = false;
[[maybe_unused]] std::filesystem::path wallpaper_path;
[[maybe_unused]] bool keep_subwindows = true;
[[maybe_unused]] std::filesystem::path path_ini_file;
[[maybe_unused]] bg_mode current_bg_mode = bg_mode::BG_NONE;

namespace {

//! ワイド文字列の各符号単位を、失敗したときに読める 16 進で並べる
std::string code_units(std::wstring_view wide)
{
    std::string text;
    for (const auto unit : wide) {
        if (!text.empty()) {
            text.push_back(' ');
        }
        text += fmt::format("{:04X}", static_cast<unsigned>(static_cast<std::uint16_t>(unit)));
    }
    return text;
}

//! write_utf16_ini_file() が書く BOM 付き UTF-16LE のバイト列
std::string utf16le_file_bytes(std::wstring_view wide)
{
    std::string bytes;
    bytes.push_back('\xff');
    bytes.push_back('\xfe');
    const auto *raw = reinterpret_cast<const char *>(wide.data());
    bytes.append(raw, wide.size() * sizeof(wchar_t));
    return bytes;
}

//! テストのたびに消す ini ファイル
class ScratchIni {
public:
    ScratchIni()
    {
        static auto serial = 0;
        ++serial;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        this->path = std::filesystem::temp_directory_path() / ("hengband-ini-" + std::to_string(stamp) + "-" + std::to_string(serial) + ".ini");
    }

    ScratchIni(const ScratchIni &) = delete;
    ScratchIni &operator=(const ScratchIni &) = delete;

    ~ScratchIni()
    {
        std::error_code ec;
        std::filesystem::remove(this->path, ec);
        auto tmp = this->path;
        tmp += L".tmp";
        std::filesystem::remove(tmp, ec);
    }

    void write_bytes(std::string_view bytes) const
    {
        std::ofstream output(this->path, std::ios::binary | std::ios::trunc);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.close();
        if (!output) {
            throw std::runtime_error("failed to write the ini fixture");
        }
    }

    std::filesystem::path path;
};

//! 置き換えや書き込みの失敗に使うディレクトリ
class ScratchDir {
public:
    ScratchDir()
    {
        static auto serial = 0;
        ++serial;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        this->path = std::filesystem::temp_directory_path() / ("hengband-ini-dir-" + std::to_string(stamp) + "-" + std::to_string(serial));
        std::error_code ec;
        if (!std::filesystem::create_directory(this->path, ec) || ec) {
            throw std::runtime_error("failed to create the ini test directory");
        }
    }

    ScratchDir(const ScratchDir &) = delete;
    ScratchDir &operator=(const ScratchDir &) = delete;

    ~ScratchDir()
    {
        std::error_code ec;
        auto tmp = this->path;
        tmp += L".tmp";
        std::filesystem::remove(tmp, ec);
        std::filesystem::remove_all(this->path, ec);
    }

    std::filesystem::path path;
};

//! ほかのプロセスが開いている ini の代わりに、共有を拒んで開いたファイル
class ExclusiveFile {
public:
    explicit ExclusiveFile(const std::filesystem::path &path)
    {
        this->handle = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    ExclusiveFile(const ExclusiveFile &) = delete;
    ExclusiveFile &operator=(const ExclusiveFile &) = delete;

    ~ExclusiveFile()
    {
        if (this->handle != INVALID_HANDLE_VALUE) {
            CloseHandle(this->handle);
        }
    }

    bool opened() const
    {
        return this->handle != INVALID_HANDLE_VALUE;
    }

private:
    HANDLE handle = INVALID_HANDLE_VALUE;
};

std::filesystem::path temporary_sibling(const std::filesystem::path &path)
{
    auto tmp = path;
    tmp += L".tmp";
    return tmp;
}

}

TEST_CASE("read_ini_bytes returns an empty string when the ini file is missing")
{
    const ScratchIni ini;
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, std::string());
}

TEST_CASE("read_ini_bytes returns an empty string for an empty ini file")
{
    const ScratchIni ini;
    ini.write_bytes("");
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, std::string());
}

TEST_CASE("read_ini_bytes returns the ini bytes")
{
    const ScratchIni ini;
    const std::string fixture("\xff\xfe\x41\x00", 4);
    ini.write_bytes(fixture);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, fixture);
}

TEST_CASE("read_ini_bytes returns nullopt when the ini file cannot be opened")
{
    const ScratchIni ini;
    ini.write_bytes("locked");
    const ExclusiveFile lock(ini.path);
    REQUIRE_UNARY(lock.opened());
    const auto bytes = read_ini_bytes(ini.path);
    CHECK_UNARY_FALSE(bytes.has_value());
}

TEST_CASE("decode_ini_text returns an empty string for empty input")
{
    const auto wide = decode_ini_text({}, SHIFT_JIS_CODE_PAGE, MB_ERR_INVALID_CHARS);
    REQUIRE_UNARY(wide.has_value());
    CHECK_EQ(code_units(*wide), "");
}

TEST_CASE("decode_ini_text rejects a NUL in the ini text")
{
    constexpr std::string_view text("a\0b", 3);
    const auto permissive = decode_ini_text(text, SHIFT_JIS_CODE_PAGE, 0);
    const auto strict = decode_ini_text(text, CP_UTF8, MB_ERR_INVALID_CHARS);
    CHECK_UNARY_FALSE(permissive.has_value());
    CHECK_UNARY_FALSE(strict.has_value());
}

TEST_CASE("decode_ini_text reads a BOM-less ini as CP932")
{
    // CP932 の半角カナ「ﾃｩ」(C3 A9) は、UTF-8 の é (U+00E9) と同じバイト列
    const auto wide = decode_ini_text("\xc3\xa9", SHIFT_JIS_CODE_PAGE, MB_ERR_INVALID_CHARS);
    REQUIRE_UNARY(wide.has_value());
    CHECK_EQ(code_units(*wide), "FF83 FF69");
}

TEST_CASE("decode_ini_text reads UTF-8 when asked")
{
    const auto wide = decode_ini_text("\xc3\xa9", CP_UTF8, MB_ERR_INVALID_CHARS);
    REQUIRE_UNARY(wide.has_value());
    CHECK_EQ(code_units(*wide), "00E9");
}

TEST_CASE("decode_ini_text rejects invalid bytes when errors are requested")
{
    // CP932 の 0x80 は MB_ERR_INVALID_CHARS でも U+0080 になる。0xA0 はエラーになる。
    const auto cp932 = decode_ini_text("\xa0", SHIFT_JIS_CODE_PAGE, MB_ERR_INVALID_CHARS);
    const auto utf8 = decode_ini_text("\xff", CP_UTF8, MB_ERR_INVALID_CHARS);
    CHECK_UNARY_FALSE(cp932.has_value());
    CHECK_UNARY_FALSE(utf8.has_value());
}

TEST_CASE("decode_ini_text replaces invalid bytes when errors are allowed")
{
    // フラグ 0 の CP932 は、読めない 0xA0 を私用領域の U+F8F0 にする。UTF-8 の壊れたバイトは U+FFFD にする。
    const auto cp932 = decode_ini_text("\xa0", SHIFT_JIS_CODE_PAGE, 0);
    REQUIRE_UNARY(cp932.has_value());
    CHECK_EQ(code_units(*cp932), "F8F0");

    const auto utf8 = decode_ini_text("\xff", CP_UTF8, 0);
    REQUIRE_UNARY(utf8.has_value());
    CHECK_EQ(code_units(*utf8), "FFFD");
}

TEST_CASE("write_utf16_ini_file writes a BOM and UTF-16LE")
{
    const ScratchIni ini;
    CHECK_UNARY(write_utf16_ini_file(ini.path, L"A\u65e5"));
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L"A\u65e5"));
}

TEST_CASE("write_utf16_ini_file writes only a BOM for an empty text")
{
    const ScratchIni ini;
    CHECK_UNARY(write_utf16_ini_file(ini.path, L""));
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L""));
}

TEST_CASE("write_utf16_ini_file returns false when the path cannot be written")
{
    const ScratchDir dir;
    CHECK_UNARY_FALSE(write_utf16_ini_file(dir.path, L"A"));
}

TEST_CASE("replace_with_utf16_ini_file replaces the ini and removes the temporary file")
{
    const ScratchIni ini;
    ini.write_bytes("old");
    CHECK_UNARY(replace_with_utf16_ini_file(ini.path, L"A"));
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L"A"));
    CHECK_UNARY_FALSE(std::filesystem::exists(temporary_sibling(ini.path)));
}

TEST_CASE("replace_with_utf16_ini_file leaves the original when the replacement fails")
{
    const ScratchDir dir;
    CHECK_UNARY_FALSE(replace_with_utf16_ini_file(dir.path, L"A"));
    CHECK_UNARY(std::filesystem::is_directory(dir.path));
    CHECK_UNARY_FALSE(std::filesystem::exists(temporary_sibling(dir.path)));
}

TEST_CASE("make_ini_reading_copy returns null for an empty text")
{
    const auto copy = make_ini_reading_copy(L"");
    CHECK_EQ(copy.get(), nullptr);
}

TEST_CASE("make_ini_reading_copy writes a temporary UTF-16LE file")
{
    auto copy = make_ini_reading_copy(L"A");
    REQUIRE_NE(copy.get(), nullptr);
    const auto path = copy->get_path();
    const auto bytes = read_ini_bytes(path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L"A"));
    copy.reset();
    CHECK_UNARY_FALSE(std::filesystem::exists(path));
}

TEST_CASE("prepare_utf16_ini_file creates a BOM-only ini when the file is missing")
{
    const ScratchIni ini;
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L""));
    CHECK_UNARY_FALSE(std::filesystem::exists(temporary_sibling(ini.path)));
}

TEST_CASE("prepare_utf16_ini_file converts an empty ini to a BOM-only UTF-16LE file")
{
    const ScratchIni ini;
    ini.write_bytes("");
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L""));
}

TEST_CASE("prepare_utf16_ini_file keeps an existing UTF-16LE ini")
{
    const ScratchIni ini;
    const auto original = utf16le_file_bytes(L"A");
    ini.write_bytes(original);
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, original);
}

TEST_CASE("prepare_utf16_ini_file leaves a UTF-16BE ini unchanged")
{
    const ScratchIni ini;
    const std::string original("\xfe\xff\x00\x41", 4);
    ini.write_bytes(original);
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY_FALSE(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, original);
}

TEST_CASE("prepare_utf16_ini_file converts a UTF-8 BOM ini as UTF-8")
{
    const ScratchIni ini;
    ini.write_bytes("\xef\xbb\xbf\xc3\xa9");
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L"\u00e9"));
}

TEST_CASE("prepare_utf16_ini_file converts a BOM-less ini as CP932")
{
    const ScratchIni ini;
    ini.write_bytes("\xc3\xa9");
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, utf16le_file_bytes(L"\uff83\uff69"));
}

TEST_CASE("prepare_utf16_ini_file does not overwrite an ini that contains invalid bytes")
{
    const ScratchIni ini;
    // 0x80 は CP932 として通る。0xA0 は MB_ERR_INVALID_CHARS で失敗し、元の ini は残る。
    const std::string original("\xa0", 1);
    ini.write_bytes(original);
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY_FALSE(prepared.is_utf16);
    REQUIRE_NE(prepared.reading_copy.get(), nullptr);
    const auto original_bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(original_bytes.has_value());
    CHECK_EQ(*original_bytes, original);
    const auto copy_bytes = read_ini_bytes(prepared.reading_copy->get_path());
    REQUIRE_UNARY(copy_bytes.has_value());
    CHECK_EQ(*copy_bytes, utf16le_file_bytes(L"\uf8f0"));
}

TEST_CASE("prepare_utf16_ini_file does not overwrite a UTF-8 BOM ini that contains invalid bytes")
{
    const ScratchIni ini;
    const std::string original("\xef\xbb\xbf\xff", 4);
    ini.write_bytes(original);
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY_FALSE(prepared.is_utf16);
    REQUIRE_NE(prepared.reading_copy.get(), nullptr);
    const auto original_bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(original_bytes.has_value());
    CHECK_EQ(*original_bytes, original);
    const auto copy_bytes = read_ini_bytes(prepared.reading_copy->get_path());
    REQUIRE_UNARY(copy_bytes.has_value());
    CHECK_EQ(*copy_bytes, utf16le_file_bytes(L"\ufffd"));
}

TEST_CASE("prepare_utf16_ini_file does not overwrite an ini that contains a NUL")
{
    const ScratchIni ini;
    const std::string original("a\0b", 3);
    ini.write_bytes(original);
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY_FALSE(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    REQUIRE_UNARY(bytes.has_value());
    CHECK_EQ(*bytes, original);
}

TEST_CASE("prepare_utf16_ini_file returns an empty result when the ini cannot be read")
{
    const ScratchIni ini;
    ini.write_bytes("locked");
    const ExclusiveFile lock(ini.path);
    REQUIRE_UNARY(lock.opened());
    const auto prepared = prepare_utf16_ini_file(ini.path);
    CHECK_UNARY_FALSE(prepared.is_utf16);
    CHECK_EQ(prepared.reading_copy.get(), nullptr);
    const auto bytes = read_ini_bytes(ini.path);
    CHECK_UNARY_FALSE(bytes.has_value());
}

#endif
