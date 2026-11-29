/*!
 * @file main-win-ini-file.cpp
 * @brief Windows版の ini ファイルを UTF-16LE にする
 */

#include "main-win/main-win-ini-file.h"

#ifdef JP
#include "main-win/main-win-utils.h"
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

constexpr std::string_view UTF16LE_BOM = "\xff\xfe"; //!< UTF-16LE の BOM
constexpr std::string_view UTF16BE_BOM = "\xfe\xff"; //!< UTF-16BE の BOM
constexpr std::string_view UTF8_BOM = "\xef\xbb\xbf"; //!< UTF-8 の BOM

/*!
 * @brief ini ファイルの中身を読む
 * @param path ini ファイルのパス
 * @return ini の中身。ini が無ければ空。ini があっても読めなければ (ほかのプロセスが開いているなど) tl::nullopt
 */
tl::optional<std::string> read_ini_bytes(const std::filesystem::path &path)
{
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        if (ec) {
            return tl::nullopt;
        }

        return std::string();
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        return tl::nullopt;
    }

    std::string bytes(std::istreambuf_iterator<char>(ifs), {});
    if (ifs.bad()) {
        return tl::nullopt;
    }

    return bytes;
}

/*!
 * @brief ini ファイルの中身を UTF-16 に変換する
 * @param text ini の中身 (BOM を除く)
 * @param code_page text のコードページ
 * @param flags MultiByteToWideChar() のフラグ
 * @return UTF-16 の中身。変換できない・NUL を含む (壊れている) なら tl::nullopt
 * @details 変換した文字列は NUL で切れるので、NUL の後ろを失って元の ini を上書きしないよう、NUL を含む ini は変換しない。
 */
tl::optional<std::wstring> decode_ini_text(std::string_view text, UINT code_page, DWORD flags)
{
    if (text.empty()) {
        return std::wstring();
    }

    if (text.find('\0') != std::string_view::npos) {
        return tl::nullopt;
    }

    to_wchar wide_text(text, code_page, flags);
    if (wide_text.wc_str() == nullptr) {
        return tl::nullopt;
    }

    return std::wstring(wide_text.wc_str());
}

/*!
 * @brief UTF-16LE (BOM 付き) の ini ファイルを書く
 * @param path 書くファイルのパス
 * @param wide ini の中身
 * @return 書けたら true
 */
bool write_utf16_ini_file(const std::filesystem::path &path, std::wstring_view wide)
{
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    ofs.write(UTF16LE_BOM.data(), UTF16LE_BOM.length());
    ofs.write(reinterpret_cast<const char *>(wide.data()), wide.length() * sizeof(wchar_t));
    ofs.close();
    return !ofs.fail();
}

/*!
 * @brief ini ファイルを UTF-16LE の中身で置き換える
 * @param path ini ファイルのパス
 * @param wide ini の中身
 * @return 置き換えられたら true
 * @details 失敗したときに設定を失わないよう、一時ファイルに書いてから置き換える。
 */
bool replace_with_utf16_ini_file(const std::filesystem::path &path, std::wstring_view wide)
{
    auto tmp_path = path;
    tmp_path += L".tmp";
    std::error_code ec;
    if (!write_utf16_ini_file(tmp_path, wide) || !MoveFileExW(tmp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        std::filesystem::remove(tmp_path, ec);
        return false;
    }

    return true;
}

/*!
 * @brief UTF-16LE にできなかった ini を読むための写しを、一時フォルダに作る
 * @param wide ini の中身
 * @return 写し。中身が空か、作れなければ nullptr
 */
std::unique_ptr<TempFile> make_ini_reading_copy(std::wstring_view wide)
{
    if (wide.empty()) {
        return nullptr;
    }

    auto copy = std::make_unique<TempFile>();
    copy->close(); // 中身は write_utf16_ini_file() で書くので、TempFile のストリームは使わない (開けなかったことも問わない)
    if (copy->get_path().empty() || !write_utf16_ini_file(copy->get_path(), wide)) {
        return nullptr;
    }

    return copy;
}

/*!
 * @brief ini ファイルを UTF-16LE (BOM 付き) にする
 * @param path ini ファイルのパス
 * @details 日本語版は内部の文字コードが UTF-8 で、マニフェストで ANSI のコードページを UTF-8 にしているので、
 * A 版のプロファイルの API は BOM の無い ini の中身も UTF-8 として読み書きする。
 * そのままでは、旧版の日本語版が CP932 で書いた ini (フォント名など) を読めず、UTF-8 で書いた ini を旧版で読めない。
 * UTF-16LE の ini なら、A 版の API は ini の中身とプロセスの ANSI のコードページの間で変換するので、旧版でも今の版でも読み書きできる。
 * そこで、ini が無ければ BOM だけの ini を作り、BOM の無い ini は UTF-16LE に一度だけ変換する。
 * UTF-8 の BOM の付いた ini (エディタで UTF-8 で保存したもの) は UTF-8 として、BOM の無い ini は CP932 として読む
 * (旧版の日本語版は、ANSI のコードページが CP932 の日本語の Windows を前提にしていた)。
 * BOM の無い ini を UTF-8 として読めるかで決めないのは、CP932 の半角カナの並び (「ﾃｩ」の C3 A9 など) が UTF-8 としても読めるため。
 * 読めないバイトのある ini は、置き換えて元のバイト列を失わないよう、変換せずに残す (MB_ERR_INVALID_CHARS)。
 * UTF-16LE にできなかった ini (読めないバイトがある、読み取り専用で置き換えられないなど) は、
 * A 版の API で UTF-8 として読むとフォント名などが化けるので、UTF-16LE に変換した写しを一時フォルダに作って読む
 * (読めないバイトは置き換える)。
 * @return ini を UTF-16LE にできたか、と読むための写し。ini を開けない・UTF-16BE (エディタで保存したもの)・NUL を含むなら、写しを作らずに残す
 */
PreparedIniFile prepare_utf16_ini_file(const std::filesystem::path &path)
{
    // ini があっても読めなければ (ほかのプロセスが開いているなど)、設定を消さないよう何もしない
    const auto bytes = read_ini_bytes(path);
    if (!bytes) {
        return {};
    }

    if (bytes->starts_with(UTF16LE_BOM)) {
        return PreparedIniFile(true);
    }

    // UTF-16BE の ini はエディタで保存したもので、プロファイルの API では読めないが、読み替えずに残す
    if (bytes->starts_with(UTF16BE_BOM)) {
        return {};
    }

    const auto is_utf8 = bytes->starts_with(UTF8_BOM);
    const auto text = std::string_view(*bytes).substr(is_utf8 ? UTF8_BOM.length() : 0);
    const auto code_page = is_utf8 ? CP_UTF8 : SHIFT_JIS_CODE_PAGE;
    if (const auto wide = decode_ini_text(text, code_page, MB_ERR_INVALID_CHARS)) {
        if (replace_with_utf16_ini_file(path, *wide)) {
            return PreparedIniFile(true);
        }

        return PreparedIniFile(false, make_ini_reading_copy(*wide));
    }

    // 読めないバイトのある ini は、元の ini を上書きしないよう変換せずに残し、置き換えを許した写しを読む
    const auto wide = decode_ini_text(text, code_page, 0);
    return PreparedIniFile(false, wide ? make_ini_reading_copy(*wide) : nullptr);
}
#endif
