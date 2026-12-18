/*!
 * @file x11-settings.cpp
 * @date 2026/12/19
 * @author Habu
 * @brief X11 版のウィンドウの設定 (x11.json) の読み書きと重ね合わせの実装
 * @details X には依存しない。Windows では使わない
 */

#include "main-unix/x11-settings.h"
#include "term/gameterm.h"
#include "util/finalizer.h"
#include "util/string-processor.h"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <fmt/format.h>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace {
//! 設定ファイルの形式の版。読めない項目は保存のときに消えるので、項目を足したら上げる。古い版は新しい版のファイルを読まず、上書きもしない
constexpr auto SETTINGS_FILE_VERSION = 4;

//! 余白の上限 (画素)
constexpr auto MAX_INNER_BORDER = 255;

//! 位置の上限 (画素)。X の座標は 16 ビットの符号付き整数
constexpr auto MAX_POSITION = 32767;

//! たどるシンボリックリンクの段数の上限。循環するリンクで止まらなくならないため (Linux の上限と同じ)
constexpr auto MAX_SYMLINK_DEPTH = 40;

/*!
 * @brief 範囲内の値だけを残す
 * @param value 値
 * @param min 下限
 * @param max 上限
 * @return 範囲内なら値、範囲外か値が無ければ tl::nullopt
 */
tl::optional<int> within(tl::optional<int> value, int min, int max)
{
    return value.and_then([min, max](int v) { return ((v >= min) && (v <= max)) ? tl::make_optional(v) : tl::nullopt; });
}

/*!
 * @brief JSON のオブジェクトの整数の欄を読む
 * @param object オブジェクト
 * @param key 欄の名前
 * @param min 下限
 * @param max 上限
 * @return 範囲内の整数。欄が無い、整数でない、範囲外のときは tl::nullopt (手で編集した値を丸めて使わない)
 */
tl::optional<int> read_int(const nlohmann::json &object, std::string_view key, int min, int max)
{
    const auto it = object.find(key);
    if ((it == object.end()) || !it->is_number_integer()) {
        return tl::nullopt;
    }

    const auto fits = it->is_number_unsigned() ? std::in_range<int>(it->get<uint64_t>()) : std::in_range<int>(it->get<int64_t>());
    return fits ? within(it->get<int>(), min, max) : tl::nullopt;
}

/*!
 * @brief JSON のオブジェクトから真偽値を読む
 * @param object オブジェクト
 * @param key 欄の名前
 * @return 真偽値。無い、真偽値でないときは tl::nullopt
 */
tl::optional<bool> read_bool(const nlohmann::json &object, std::string_view key)
{
    const auto it = object.find(key);
    if ((it == object.end()) || !it->is_boolean()) {
        return tl::nullopt;
    }

    return it->get<bool>();
}

/*!
 * @brief JSON のオブジェクトの文字列の欄を読む
 * @param object オブジェクト
 * @param key 欄の名前
 * @return 空でない文字列。欄が無い、文字列でない、空のときは tl::nullopt
 */
tl::optional<std::string> read_string(const nlohmann::json &object, std::string_view key)
{
    const auto it = object.find(key);
    if ((it == object.end()) || !it->is_string() || it->get_ref<const std::string &>().empty()) {
        return tl::nullopt;
    }

    return it->get<std::string>();
}

/*!
 * @brief JSON のオブジェクトからフォントの種類を読む
 * @param object オブジェクト
 * @return TrueType フォントなら true、ビットマップフォントなら false。無い、"truetype" でも "bitmap" でもないときは tl::nullopt
 */
tl::optional<bool> read_font_type(const nlohmann::json &object)
{
    const auto font_type = read_string(object, "font_type");
    if (font_type == "truetype") {
        return true;
    }

    if (font_type == "bitmap") {
        return false;
    }

    return tl::nullopt;
}

//! タイルの種類と、設定ファイルに書く名前
constexpr std::array<std::pair<X11Graphics, std::string_view>, 4> GRAPHICS_NAMES{ {
    { X11Graphics::NONE, "none" },
    { X11Graphics::ORIGINAL, "8x8" },
    { X11Graphics::ADAM_BOLT, "16x16" },
    { X11Graphics::ORIGINAL_TERRAIN, "original32" },
} };

/*!
 * @brief JSON のオブジェクトからタイルの種類を読む
 * @param object オブジェクト
 * @return タイルの種類。無い、GRAPHICS_NAMES の名前でないときは tl::nullopt
 */
tl::optional<X11Graphics> read_graphics(const nlohmann::json &object)
{
    const auto name = read_string(object, "graphics");
    if (!name) {
        return tl::nullopt;
    }

    const auto it = std::ranges::find(GRAPHICS_NAMES, *name, [](const auto &entry) { return entry.second; });
    return (it == GRAPHICS_NAMES.end()) ? tl::nullopt : tl::make_optional(it->first);
}

/*!
 * @brief タイルの種類を設定ファイルに書く名前にする
 * @param graphics タイルの種類
 * @return 設定ファイルに書く名前
 */
std::string_view graphics_name(X11Graphics graphics)
{
    const auto it = std::ranges::find(GRAPHICS_NAMES, graphics, [](const auto &entry) { return entry.first; });
    return it->second;
}

/*!
 * @brief ターミナルの設定を JSON から読む
 * @param object ターミナルの設定のオブジェクト
 * @return 設定。オブジェクトでなければ何も指定しない設定
 */
X11TermSettings read_term(const nlohmann::json &object)
{
    if (!object.is_object()) {
        return {};
    }

    return {
        .truetype_font = read_string(object, "truetype_font"),
        .bitmap_font = read_string(object, "bitmap_font"),
        .cols = read_int(object, "cols", 1, X11SettingsFile::MAX_TERM_LENGTH),
        .rows = read_int(object, "rows", 1, X11SettingsFile::MAX_TERM_LENGTH),
        .x = read_int(object, "x", 0, MAX_POSITION),
        .y = read_int(object, "y", 0, MAX_POSITION),
        .inner_border_x = read_int(object, "inner_border_x", 1, MAX_INNER_BORDER),
        .inner_border_y = read_int(object, "inner_border_y", 1, MAX_INNER_BORDER),
        .visible = read_bool(object, "visible"),
        .use_common_font = read_bool(object, "use_common_font"),
    };
}

/*!
 * @brief 共通のフォントの設定を JSON から読む
 * @param object 共通のフォントの設定のオブジェクト
 * @return 設定。オブジェクトでなければ何も指定しない設定
 */
X11FontNames read_font_names(const nlohmann::json &object)
{
    if (!object.is_object()) {
        return {};
    }

    return {
        .truetype_font = read_string(object, "truetype_font"),
        .bitmap_font = read_string(object, "bitmap_font"),
    };
}

/*!
 * @brief 値があるときだけ JSON のオブジェクトに書く
 * @param object オブジェクト
 * @param key 欄の名前
 * @param value 値
 */
template <typename T>
void write_if_present(nlohmann::ordered_json &object, std::string_view key, const tl::optional<T> &value)
{
    if (value) {
        object[key] = *value;
    }
}

/*!
 * @brief 環境変数の整数を読む
 * @param lookup 環境変数を読む関数
 * @param name 環境変数の名前
 * @return 整数。無い、整数でないときは tl::nullopt
 */
tl::optional<int> read_env_int(const X11EnvironmentLookup &lookup, std::string_view name)
{
    return lookup(name).and_then([](const std::string &value) { return str_to_num<int>(value); });
}

/*!
 * @brief 環境変数の列数・行数・余白を上限で頭打ちにする
 * @param value 環境変数の値
 * @param max 上限
 * @return 正の整数を上限で頭打ちにした値。無い、整数でない、正でないときは tl::nullopt
 * @details 上限を超える値も、指定を無視せず上限まで広げる
 */
tl::optional<int> clamp_env_value(tl::optional<int> value, int max)
{
    return value.and_then([max](int v) { return (v >= 1) ? tl::make_optional(std::min(v, max)) : tl::nullopt; });
}

/*!
 * @brief 環境変数の文字列を読む
 * @param lookup 環境変数を読む関数
 * @param name 環境変数の名前
 * @return 空でない値。無い、空のときは tl::nullopt (設定ファイルと同じく、空の値は指定の無いものとして下の層の値を使う)
 */
tl::optional<std::string> read_env_string(const X11EnvironmentLookup &lookup, std::string_view name)
{
    return lookup(name).and_then([](std::string value) { return value.empty() ? tl::nullopt : tl::make_optional(std::move(value)); });
}

/*!
 * @brief 上の層に値があればそれを、無ければ下の層の値を返す
 * @param lower 下の層の値
 * @param upper 上の層の値
 * @return 重ねた値
 */
template <typename T>
tl::optional<T> pick(const tl::optional<T> &lower, const tl::optional<T> &upper)
{
    return upper ? upper : lower;
}
/*!
 * @brief ファイルを新しく作る
 * @param path ファイルのパス
 * @param mode 作るファイルのモード (umask で削られる)
 * @return ファイル記述子。作れないときは負の値
 * @details 既にあるファイルは開かず、シンボリックリンクもたどらない。同じ名前が残っていたら (同じプロセス ID で前に落ちたとき) 消してから作り直す。
 * 消した後にリンクを置かれても O_EXCL で失敗するので、リンク先は書き換えない
 */
int create_new_file(const std::filesystem::path &path, mode_t mode)
{
    constexpr auto flags = O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC;
    const auto fd = open(path.c_str(), flags, mode);
    if ((fd >= 0) || (errno != EEXIST)) {
        return fd;
    }

    unlink(path.c_str());
    return open(path.c_str(), flags, mode);
}

/*!
 * @brief 文字列をすべてファイル記述子に書く
 * @param fd ファイル記述子
 * @param text 書く文字列
 * @return すべて書けたら true
 */
bool write_all(int fd, std::string_view text)
{
    while (!text.empty()) {
        const auto written = write(fd, text.data(), text.size());
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }

            return false;
        }

        text.remove_prefix(static_cast<size_t>(written));
    }

    return true;
}

/*!
 * @brief シンボリックリンクをたどって書き込む先のパスを求める
 * @param path 設定ファイルのパス
 * @return リンクでなければそのまま、リンクならリンク先のパス (リンク先が無くてもリンク先)。読めない、または深すぎるときは tl::nullopt
 */
tl::optional<std::filesystem::path> resolve_symlink(const std::filesystem::path &path)
{
    std::filesystem::path target_path = path;
    std::error_code ec;
    for (int depth = 0; std::filesystem::is_symlink(std::filesystem::symlink_status(target_path, ec)); depth++) {
        const auto link = std::filesystem::read_symlink(target_path, ec);
        if (ec || (depth >= MAX_SYMLINK_DEPTH)) {
            return tl::nullopt;
        }

        target_path = link.is_absolute() ? link : (target_path.parent_path() / link);
    }

    return target_path;
}
}

/*!
 * @brief 設定ファイルの中身を読む
 * @param text 設定ファイルの中身 (UTF-8)
 * @return 設定。欄ごとに、無い・型が違う・範囲外の値は指定の無いものとして読む。
 * 空白だけの中身は、何も指定しない設定とする (書き込みの途中で止まった空のファイルを、書き直せるようにするため)。
 * JSON として読めない、オブジェクトでない、形式の版が新しいときは tl::nullopt
 */
tl::optional<X11Settings> X11SettingsFile::parse(std::string_view text)
{
    if (text.find_first_not_of(" \t\r\n") == std::string_view::npos) {
        return X11Settings{};
    }

    try {
        const auto json = nlohmann::json::parse(text);
        if (!json.is_object()) {
            return tl::nullopt;
        }

        // 版は、新しい版の形式を読み違えて上書きしないためにだけ見る
        if (json.contains("version") && !read_int(json, "version", 0, SETTINGS_FILE_VERSION)) {
            return tl::nullopt;
        }

        X11Settings settings;
        settings.use_truetype = read_font_type(json);
        settings.term_count = read_int(json, "term_count", 1, MAX_TERM_DATA);
        if (const auto it = json.find("common_font"); it != json.end()) {
            settings.common_font = read_font_names(*it);
        }

        settings.graphics = read_graphics(json);
        settings.bigtile = read_bool(json, "bigtile");
        settings.double_map_size = read_bool(json, "double_map_size");
        settings.sound = read_bool(json, "sound");
        settings.music = read_bool(json, "music");

        if (const auto it = json.find("terms"); (it != json.end()) && it->is_array()) {
            const auto count = std::min(it->size(), settings.terms.size());
            for (size_t i = 0; i < count; i++) {
                settings.terms[i] = read_term((*it)[i]);
            }
        }

        return settings;
    } catch (const nlohmann::json::exception &) {
        return tl::nullopt;
    }
}

/*!
 * @brief 設定を設定ファイルの中身にする
 * @param settings 設定
 * @return 設定ファイルの中身 (UTF-8)。指定の無い項目は書かない
 */
std::string X11SettingsFile::dump(const X11Settings &settings)
{
    nlohmann::ordered_json json = { { "version", SETTINGS_FILE_VERSION } };
    if (settings.use_truetype) {
        json["font_type"] = *settings.use_truetype ? "truetype" : "bitmap";
    }

    write_if_present(json, "term_count", settings.term_count);
    auto common_font = nlohmann::ordered_json::object();
    write_if_present(common_font, "truetype_font", settings.common_font.truetype_font);
    write_if_present(common_font, "bitmap_font", settings.common_font.bitmap_font);
    if (!common_font.empty()) {
        json["common_font"] = std::move(common_font);
    }

    if (settings.graphics) {
        json["graphics"] = std::string(graphics_name(*settings.graphics));
    }

    write_if_present(json, "bigtile", settings.bigtile);
    write_if_present(json, "double_map_size", settings.double_map_size);
    write_if_present(json, "sound", settings.sound);
    write_if_present(json, "music", settings.music);

    auto terms = nlohmann::ordered_json::array();
    for (const auto &term : settings.terms) {
        auto object = nlohmann::ordered_json::object();
        write_if_present(object, "truetype_font", term.truetype_font);
        write_if_present(object, "bitmap_font", term.bitmap_font);
        write_if_present(object, "cols", term.cols);
        write_if_present(object, "rows", term.rows);
        write_if_present(object, "x", term.x);
        write_if_present(object, "y", term.y);
        write_if_present(object, "inner_border_x", term.inner_border_x);
        write_if_present(object, "inner_border_y", term.inner_border_y);
        write_if_present(object, "visible", term.visible);
        write_if_present(object, "use_common_font", term.use_common_font);
        terms.push_back(std::move(object));
    }

    json["terms"] = std::move(terms);
    return json.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace).append("\n");
}

/*!
 * @brief 設定ファイルを読む
 * @param path 設定ファイルのパス
 * @return 設定。ファイルが無ければ何も指定しない設定。読めない、中身が設定として読めないときは理由
 * (呼び出し側は、手で編集した中身を失わないよう、終了時に上書きしない)
 */
tl::expected<X11Settings, std::string> X11SettingsFile::load(const std::filesystem::path &path)
{
    std::error_code ec;
    const auto status = std::filesystem::status(path, ec);
    if (status.type() == std::filesystem::file_type::not_found) {
        return X11Settings{};
    }

    if (ec) {
        return tl::make_unexpected(fmt::format("Cannot check the X11 settings file '{}': {}", path.string(), ec.message()));
    }

    if (!std::filesystem::is_regular_file(status)) {
        return tl::make_unexpected(fmt::format("The X11 settings file '{}' is not a regular file", path.string()));
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        return tl::make_unexpected(fmt::format("Cannot open the X11 settings file '{}'", path.string()));
    }

    // libstdc++ は読み込みの失敗 (EIO など) を streambuf から例外で知らせ、istreambuf_iterator はストリームの状態を通さないので、例外も読めなかったものとして扱う
    std::string text;
    try {
        text.assign(std::istreambuf_iterator<char>(ifs), {});
    } catch (const std::ios_base::failure &) {
        return tl::make_unexpected(fmt::format("Cannot read the X11 settings file '{}'", path.string()));
    }

    if (ifs.bad()) {
        return tl::make_unexpected(fmt::format("Cannot read the X11 settings file '{}'", path.string()));
    }

    if (auto settings = parse(text)) {
        return std::move(*settings);
    }

    return tl::make_unexpected(fmt::format("Ignoring the broken X11 settings file '{}'", path.string()));
}

/*!
 * @brief 設定ファイルを書く
 * @param path 設定ファイルのパス
 * @param settings 設定
 * @return 書けたら true
 * @details 途中で書けなくなっても前の設定ファイルが壊れないよう、一時ファイルに書いてから置き換える。
 * 同じユーザーディレクトリで同時に終了したゲームと書き込みが混ざらないよう、一時ファイルの名前にはプロセス ID を付ける。
 * 一時ファイルは新しく作り、同じ名前に置かれたシンボリックリンクはたどらない (ほかの利用者が書けるディレクトリで、別のファイルを上書きしないため)。
 * シンボリックリンクはリンクそのものを置き換えないよう、リンク先を書き換える。元のファイルのモードは引き継ぐ。
 * 所有者の書き込みを禁じたファイルは置き換えず、成功として扱う
 */
bool X11SettingsFile::save(const std::filesystem::path &path, const X11Settings &settings)
{
    const auto resolved_path = resolve_symlink(path);
    if (!resolved_path) {
        return false;
    }

    const auto &target_path = *resolved_path;

    // 利用者が書き込みを禁じた (chmod 444 など) 設定ファイルは、固定した設定として置き換えない
    std::error_code status_ec;
    const auto status = std::filesystem::status(target_path, status_ec);
    const auto exists = !status_ec && std::filesystem::exists(status);
    if (exists && ((status.permissions() & std::filesystem::perms::owner_write) == std::filesystem::perms::none)) {
        return true;
    }

    std::filesystem::path temp_path = target_path;
    temp_path += fmt::format(".{}.tmp", getpid());
    auto is_renamed = false;
    const auto remove_temp = util::make_finalizer([&temp_path, &is_renamed] {
        if (!is_renamed) {
            std::error_code ec;
            std::filesystem::remove(temp_path, ec);
        }
    });

    // 利用者が変えたモード (chmod 600 など) を保つよう、元のファイルのモードで作る
    const auto mode = exists ? static_cast<mode_t>(status.permissions() & std::filesystem::perms::all) : static_cast<mode_t>(0666);
    const auto fd = create_new_file(temp_path, mode);
    if (fd < 0) {
        return false;
    }

    // umask で削られないよう、元のファイルのモードを付け直す。付けられなくても中身は同じなので置き換える
    if (exists) {
        fchmod(fd, mode);
    }

    const auto is_written = write_all(fd, dump(settings));
    if ((close(fd) != 0) || !is_written) {
        return false;
    }

    std::error_code ec;
    std::filesystem::rename(temp_path, target_path, ec);
    is_renamed = !ec;
    return is_renamed;
}

/*!
 * @brief 環境変数からウィンドウの設定を読む
 * @param lookup 環境変数を読む関数
 * @param use_truetype TrueType フォントを使うか。フォントの環境変数を、使う種類のフォントの設定として読む
 * @return 設定。フォントは ANGBAND_X11_FONT_<番号>、無ければ ANGBAND_X11_FONT (空の値は無いものとする)。
 * 大きさと位置は ANGBAND_X11_{COLS,ROWS,AT_X,AT_Y,IBOX,IBOY}_<番号> で、ANGBAND_X11_WINDOW_<番号> ("列,行[,X,Y[,余白X,余白Y]]") が優先する。
 * 列数・行数・余白は上限を超えれば上限にし、負の位置を含むほかの範囲外の値は、指定の無いものとして読む
 */
X11Settings X11SettingsResolver::read_environment(const X11EnvironmentLookup &lookup, bool use_truetype)
{
    X11Settings settings;
    const auto common_font = read_env_string(lookup, "ANGBAND_X11_FONT");
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        const auto name = [i](std::string_view key) { return fmt::format("ANGBAND_X11_{}_{}", key, i); };
        auto &term = settings.terms[i];
        const auto font = pick(common_font, read_env_string(lookup, fmt::format("ANGBAND_X11_FONT_{}", i)));
        font_slot(term, use_truetype) = font;
        term.cols = clamp_env_value(read_env_int(lookup, name("COLS")), X11SettingsFile::MAX_TERM_LENGTH);
        term.rows = clamp_env_value(read_env_int(lookup, name("ROWS")), X11SettingsFile::MAX_TERM_LENGTH);
        term.x = within(read_env_int(lookup, name("AT_X")), 0, MAX_POSITION);
        term.y = within(read_env_int(lookup, name("AT_Y")), 0, MAX_POSITION);
        term.inner_border_x = clamp_env_value(read_env_int(lookup, name("IBOX")), MAX_INNER_BORDER);
        term.inner_border_y = clamp_env_value(read_env_int(lookup, name("IBOY")), MAX_INNER_BORDER);

        const auto window = lookup(name("WINDOW"));
        if (!window) {
            continue;
        }

        const auto values = str_split(*window, ',', true);
        const auto value_at = [&values](size_t index) { return str_to_num<int>(values[index]); };
        // WINDOW は個別の環境変数より優先し、範囲外の値も個別の環境変数で補わずに指定の無いものとする
        if (values.size() >= 2) {
            term.cols = clamp_env_value(value_at(0), X11SettingsFile::MAX_TERM_LENGTH);
            term.rows = clamp_env_value(value_at(1), X11SettingsFile::MAX_TERM_LENGTH);
        }

        if (values.size() >= 4) {
            term.x = within(value_at(2), 0, MAX_POSITION);
            term.y = within(value_at(3), 0, MAX_POSITION);
        }

        if (values.size() >= 6) {
            term.inner_border_x = clamp_env_value(value_at(4), MAX_INNER_BORDER);
            term.inner_border_y = clamp_env_value(value_at(5), MAX_INNER_BORDER);
        }
    }

    return settings;
}

/*!
 * @brief フォントを指定する環境変数があるかを調べる
 * @param lookup 環境変数を読む関数
 * @return ANGBAND_X11_FONT か ANGBAND_X11_FONT_<番号> のどれかに空でない値があれば true
 */
bool X11SettingsResolver::has_environment_font(const X11EnvironmentLookup &lookup)
{
    if (read_env_string(lookup, "ANGBAND_X11_FONT")) {
        return true;
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (read_env_string(lookup, fmt::format("ANGBAND_X11_FONT_{}", i))) {
            return true;
        }
    }

    return false;
}

/*!
 * @brief フォントの種類を決める
 * @param file_settings 設定ファイルの設定
 * @param command_line_settings コマンドラインの設定 (-ft・-fb)
 * @param has_environment_font フォントを指定する環境変数があるか
 * @param default_use_truetype 指定が無いときの種類 (ビルドの既定)。TrueType フォントなら true
 * @return TrueType フォントを使うなら true
 * @details コマンドラインの指定を優先し、無ければ設定ファイルの種類を使う。
 * ただしフォントの環境変数があるときは、設定ファイルの種類を使わずビルドの既定にする。
 * 環境変数のフォントの名前は種類を持たないので、保存した種類と食い違うと開けず、起動できなくなるため
 */
bool X11SettingsResolver::resolve_use_truetype(const X11Settings &file_settings, const X11Settings &command_line_settings, bool has_environment_font, bool default_use_truetype)
{
    if (command_line_settings.use_truetype) {
        return *command_line_settings.use_truetype;
    }

    if (has_environment_font) {
        return default_use_truetype;
    }

    return file_settings.use_truetype.value_or(default_use_truetype);
}

/*!
 * @brief 設定を重ねる
 * @param lower 下の層の設定
 * @param upper 上の層の設定
 * @return 項目ごとに、上の層に指定があればそれを、無ければ下の層の値を採った設定。位置は x と y を組で採る
 */
X11Settings X11SettingsResolver::overlay(const X11Settings &lower, const X11Settings &upper)
{
    X11Settings settings{
        .use_truetype = pick(lower.use_truetype, upper.use_truetype),
        .term_count = pick(lower.term_count, upper.term_count),
        .common_font = {
            .truetype_font = pick(lower.common_font.truetype_font, upper.common_font.truetype_font),
            .bitmap_font = pick(lower.common_font.bitmap_font, upper.common_font.bitmap_font),
        },
        .graphics = pick(lower.graphics, upper.graphics),
        .bigtile = pick(lower.bigtile, upper.bigtile),
        .double_map_size = pick(lower.double_map_size, upper.double_map_size),
        .sound = pick(lower.sound, upper.sound),
        .music = pick(lower.music, upper.music),
    };
    for (size_t i = 0; i < settings.terms.size(); i++) {
        const auto &low = lower.terms[i];
        const auto &up = upper.terms[i];
        // 位置は x と y を組で扱う。上の層が片方だけを指定したときは、下の層の片方と組み合わせず、位置を指定しないものとする
        const auto has_position = up.x || up.y;
        settings.terms[i] = {
            .truetype_font = pick(low.truetype_font, up.truetype_font),
            .bitmap_font = pick(low.bitmap_font, up.bitmap_font),
            .cols = pick(low.cols, up.cols),
            .rows = pick(low.rows, up.rows),
            .x = has_position ? up.x : low.x,
            .y = has_position ? up.y : low.y,
            .inner_border_x = pick(low.inner_border_x, up.inner_border_x),
            .inner_border_y = pick(low.inner_border_y, up.inner_border_y),
            // 上の層がターミナルの数を指定したとき (コマンドラインの -n) は、それで表示を決め直すので、下の層の表示の有無を使わない
            .visible = upper.term_count ? up.visible : pick(low.visible, up.visible),
            .use_common_font = pick(low.use_common_font, up.use_common_font),
        };
    }

    return settings;
}

/*!
 * @brief ウィンドウの設定を既定値で補う
 * @param term ターミナルの設定
 * @param is_main メインのウィンドウか。メインのウィンドウは最小の大きさより小さく、大きさのヒントの最大より大きくしない
 * @return 配置。列数・行数の既定は 80×24、余白の既定は 1 画素
 */
X11WindowLayout X11SettingsResolver::layout(const X11TermSettings &term, bool is_main)
{
    const auto cols = term.cols.value_or(TERM_DEFAULT_COLS);
    const auto rows = term.rows.value_or(TERM_DEFAULT_ROWS);
    return {
        .cols = is_main ? std::clamp(cols, MAIN_TERM_MIN_COLS, X11SettingsFile::MAX_MAIN_TERM_LENGTH) : cols,
        .rows = is_main ? std::clamp(rows, MAIN_TERM_MIN_ROWS, X11SettingsFile::MAX_MAIN_TERM_LENGTH) : rows,
        .x = term.x,
        .y = term.y,
        .inner_border_x = term.inner_border_x.value_or(1),
        .inner_border_y = term.inner_border_y.value_or(1),
    };
}

/*!
 * @brief ターミナルごとに、ウィンドウを表示するかを決める
 * @param settings 重ねた設定
 * @param default_term_count ターミナルの数の指定も無いときに、先頭から表示する数
 * @return 表示するなら true。メインのウィンドウは常に true
 * @details ターミナルごとの visible があればそれに、無ければ先頭から term_count 個 (無ければ default_term_count 個) を表示する
 */
std::array<bool, MAX_TERM_DATA> X11SettingsResolver::visibility(const X11Settings &settings, int default_term_count)
{
    const auto term_count = settings.term_count.value_or(default_term_count);
    std::array<bool, MAX_TERM_DATA> visible{};
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        visible[i] = (i == 0) || settings.terms[i].visible.value_or(i < term_count);
    }

    return visible;
}

/*!
 * @brief ターミナルが共通のフォントを使うかを決める
 * @param file_term 設定ファイルのターミナルの設定
 * @param environment_term 環境変数のターミナルの設定
 * @param has_own_default_font 共通のフォントと違う既定のフォントを持つか (メインのウィンドウなど)
 * @return 共通のフォントを使うなら true
 * @details 環境変数でフォントを指定したターミナルは、その指定を使うよう共通のフォントを使わない。
 * 設定ファイルに使うかの指定があればそれに従う。無ければ、個別のフォントを保存しておらず、自分の既定のフォントも持たないターミナルは共通のフォントを使う。
 * メインのウィンドウは既定のフォントの大きさがサブウィンドウと違うので、指定が無ければ使わない
 */
bool X11SettingsResolver::uses_common_font(const X11TermSettings &file_term, const X11TermSettings &environment_term, bool has_own_default_font)
{
    if (environment_term.truetype_font || environment_term.bitmap_font) {
        return false;
    }

    if (file_term.use_common_font) {
        return *file_term.use_common_font;
    }

    return !has_own_default_font && !file_term.truetype_font && !file_term.bitmap_font;
}
