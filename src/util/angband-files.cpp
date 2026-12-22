/*!
 * @file angband-files.cpp
 * @brief ファイルパスの解決と、ファイルの読み書きの実装
 */

#include "util/angband-files.h"
#include "locale/character-encoding.h"
#include "locale/multibyte-char.h"
#include "system/angband-exceptions.h"
#include "util/string-processor.h"
#ifdef _WIN32
#include "main-win/main-win-utils.h"
#define FD_SYS_OPEN(path, oflag, pmode) _open((path), (oflag), (pmode))
#define FD_SYS_READ(fd, buf, n) _read((fd), (buf), (n))
#define FD_SYS_WRITE(fd, buf, n) _write((fd), (buf), (n))
#define FD_SYS_CLOSE(fd) _close((fd))
#define FD_SYS_LSEEK(fd, offset, whence) _lseek((fd), (offset), (whence))
#else
#define FD_SYS_OPEN(path, oflag, pmode) open((path), (oflag), (pmode))
#define FD_SYS_READ(fd, buf, n) read((fd), (buf), (n))
#define FD_SYS_WRITE(fd, buf, n) write((fd), (buf), (n))
#define FD_SYS_CLOSE(fd) close((fd))
#define FD_SYS_LSEEK(fd, offset, whence) lseek((fd), (offset), (whence))
#endif
#include <fmt/format.h>
#include <sstream>
#include <string>
#include <system_error>

#ifdef _WIN32
namespace {
/*!
 * @brief 内部の文字コードのパスを、UTF-16 に変換して std::filesystem::path にする
 * @param src 内部の文字コードのパス
 * @return パス。変換に失敗した場合は空のパス
 */
std::filesystem::path path_from_sys(std::string_view src)
{
    to_wchar wide(src);
    const auto *wstr = wide.wc_str();
    if (wstr == nullptr) {
        return {};
    }

    return std::filesystem::path(wstr);
}
}
#endif

#ifdef SET_UID

#ifndef HAVE_USLEEP

/*
 * For those systems that don't have "usleep()" but need it.
 *
 * Fake "usleep()" function grabbed from the inl netrek server -cba
 */
int usleep(uint32_t usecs)
{
    struct timeval timer;

    int nfds = 0;

    fd_set *no_fds = nullptr;
    if (usecs > 4000000L) {
        core(_("不当な usleep() 呼び出し", "Illegal usleep() call"));
    }

    timer.tv_sec = (usecs / 1000000L);
    timer.tv_usec = (usecs % 1000000L);
    if (select(nfds, no_fds, no_fds, no_fds, &timer) < 0) {
        if (errno != EINTR) {
            return -1;
        }
    }

    return 0;
}
#endif

/*
 * Hack -- External functions
 */
#ifdef SET_UID
struct passwd *getpwuid(uid_t uid);
struct passwd *getpwnam(concptr name);
#endif

/*
 * Find a default user name from the system.
 */
void user_name(char *buf, int id)
{
    struct passwd *pw;
    if ((pw = getpwuid(id))) {
        // ユーザー名は16バイトまでに切り詰める (NUL終端の分を含めて17バイト)
        constexpr auto name_bufsize = 17;
        angband_strcpy(buf, str_upcase_first(pw->pw_name), name_bufsize);
        return;
    }

    strcpy(buf, "PLAYER");
}

#endif /* SET_UID */

/*!
 * @brief 先頭の「~」をホームディレクトリに展開したパスを返す
 * @param path 展開するパス
 * @return 展開したパス。「~」で始まらなければそのまま返す。
 * 展開できない場合 (ユーザーが見つからない、ユーザー名が長すぎる) は空のパスを返す
 * @details
 * 「~user/」はユーザー user のホームディレクトリに、「~/」は現在のユーザーのホームディレクトリに置き換える。
 * プレイヤーが入力したファイル名がそのまま渡ってくるため、展開できないことを例外にせず、
 * 開けないファイルとして扱えるよう空のパスを返す。
 */
std::filesystem::path path_parse(const std::filesystem::path &path)
#ifdef SET_UID
{
    const auto file = path.string();
    if (file.empty() || (file[0] != '~')) {
        return file;
    }

    auto u = file.data() + 1;
    auto s = angband_strstr(u, PATH_SEP);
    constexpr auto user_size = 128;
    char user[user_size]{};
    if ((s != nullptr) && (s >= u + user_size)) {
        return {};
    }

    if (s != nullptr) {
        int i;
        for (i = 0; u < s; ++i) {
            user[i] = *u++;
        }

        u = user;
    }

    if (u[0] == '\0') {
        u = getlogin();
    }

    struct passwd *pw;
    if (u != nullptr) {
        pw = getpwnam(u);
    } else {
        pw = getpwuid(getuid());
    }

    if (pw == nullptr) {
        return {};
    }

    if (s == nullptr) {
        return pw->pw_dir;
    }

    std::stringstream ss;
    ss << pw->pw_dir << s;
    return ss.str();
}
#else
{
    return path;
}
#endif /* SET_UID */

/*!
 * @brief OSの差異を吸収しつつ、絶対パスを生成する.
 * @param path file 引数があるディレクトリ
 * @param file ファイル名またはディレクトリ名
 */
std::filesystem::path path_build(const std::filesystem::path &path, std::string_view file)
{
    if (file.empty()) {
        return path_parse(path);
    }

    if ((file[0] == '~') || prefix(file, PATH_SEP) || path.empty()) {
#ifdef _WIN32
        return path_from_sys(file);
#else
        return std::filesystem::path(file);
#endif
    }

    constexpr auto max_path_length = 1024;
    auto parsed_path = path_parse(path);
    if (parsed_path.empty()) {
        // 基点のディレクトリを展開できない場合は、ファイル名だけの相対パスにせず開けないパスとして扱う
        return {};
    }

#ifdef _WIN32
    // append() は std::string を ANSI のコードページで UTF-16 に変換する。ANSI のコードページと内部の文字コードは
    // 同じとは限らない (日本語の Windows の ANSI のコードページは CP932 だが、内部の文字コードは UTF-8 など) ので、自前で UTF-16 に変換してから append する
    const std::filesystem::path path_ret = parsed_path.append(path_from_sys(file).native());
    if (path_ret.native().size() > max_path_length) {
        THROW_EXCEPTION(std::runtime_error, "Path is too long!");
    }

    return path_ret;
#else
    const std::filesystem::path path_ret = parsed_path.append(file);
    const auto path_str = path_ret.string();
    if (path_str.length() > max_path_length) {
        THROW_EXCEPTION(std::runtime_error, fmt::format("Path is too long! {}", path_str));
    }

    return path_ret;
#endif
}

/*!
 * @brief ファイルのパスを作る。旧版の名前のファイルしか無ければ、今の名前に付け替えてからパスを返す
 * @param path ディレクトリのパス
 * @param file ファイル名
 * @return 読み書きに使うファイルのパス
 * @details プレイヤー名や種族名などから名前を作るユーザーファイルを開くときに使う。
 * Unix 系の日本語版では、旧版の EUC-JP の名前のファイル (旧名) しか無ければ rename_legacy_named_file() で付け替え、
 * 付け替えられなければ旧名のファイルのパスを返す。英語版と Windows 版では path_build() と同じ。
 * Windows のファイル名は UTF-16 なので、旧版 (Shift_JIS) と今の版 (UTF-8) で同じ名前になり、付け替えは要らない。
 */
std::filesystem::path path_build_inheriting_legacy_name(const std::filesystem::path &path, std::string_view file)
{
    const auto built = path_build(path, file);
#if defined(JP) && !defined(_WIN32)
    // 「~」で始まるパスは開くときに展開されるので、旧名も展開したパスで探す。展開できなければ付け替えない
    const auto parsed = path_parse(built);
    if (parsed.empty()) {
        return built;
    }

    return rename_legacy_named_file(parsed).value_or(built);
#else
    return built;
#endif
}

/*!
 * @brief OSごとの差異を吸収して、書き込み用のファイルのストリームを開く
 * @param path ファイルの相対パスまたは絶対パス (先頭の「~」は path_parse() で展開する)
 * @param mode 開くモード。追記なら std::ios::app を渡す (std::ios::out は常に付く)
 * @return 開いたストリーム。開けなければ失敗の状態のストリーム
 * @details 既定はテキストモードで、既存のファイルは切り詰める。
 */
std::ofstream open_ofstream(const std::filesystem::path &path, std::ios::openmode mode)
{
    return std::ofstream(path_parse(path), mode);
}

/*!
 * @brief OSごとの差異を吸収して、読み込み用のファイルのストリームを開く
 * @param path ファイルの相対パスまたは絶対パス (先頭の「~」は path_parse() で展開する)
 * @param mode 開くモード。バイナリなら std::ios::binary を渡す (std::ios::in は常に付く)
 * @return 開いたストリーム。開けなければ失敗の状態のストリーム
 * @details 既定はテキストモードで開く。
 */
std::ifstream open_ifstream(const std::filesystem::path &path, std::ios::openmode mode)
{
    return std::ifstream(path_parse(path), mode);
}

/*!
 * @brief 行を追記するために、テキストのファイルを追記のモードで開く
 * @param path ファイルの相対パスまたは絶対パス (先頭の「~」は path_parse() で展開する)
 * @return 開いたストリーム。開けなければ失敗の状態のストリーム
 * @details ファイルが改行で終わっていなければ、最後の行の後ろに続けて書かないよう、改行を 1 つ書いてから返す。
 * 手で編集した設定ファイルは、最後の行の後に改行が無いことがある。
 */
std::ofstream open_ofstream_to_append_lines(const std::filesystem::path &path)
{
    const auto parsed_path = path_parse(path);
    auto ends_without_newline = false;
    if (std::ifstream ifs(parsed_path, std::ios::binary); ifs.seekg(-1, std::ios::end)) {
        char last = '\n';
        ends_without_newline = ifs.get(last) && (last != '\n');
    }

    auto ofs = std::ofstream(parsed_path, std::ios::app);
    if (ofs && ends_without_newline) {
        ofs << '\n';
    }

    return ofs;
}

/*!
 * @brief 追記する前のファイルの状態を覚える
 * @param path_to_append 追記するファイルのパス (先頭の「~」は path_parse() で展開する)
 */
AppendRollback::AppendRollback(const std::filesystem::path &path_to_append)
    : path(path_parse(path_to_append))
{
    std::error_code ec;
    // 有無を調べられなかったときは、あったものとして扱う (取り消しで利用者のファイルを消さないため)
    this->existed = std::filesystem::exists(this->path, ec) || ec;
    if (!this->existed) {
        return;
    }

    const auto size = std::filesystem::file_size(this->path, ec);
    if (!ec) {
        this->size_before = size;
    }
}

/*!
 * @brief 失敗した追記を取り消し、追記する前の状態に戻す
 * @details 追記で作ったファイルは消し、あったファイルは追記する前の大きさに切り詰める。
 * 追記する前の大きさを調べられなかったときは、利用者の行を消さないよう何もしない。
 * ファイルは閉じてから呼ぶこと (Windows では開いたままのファイルの大きさを変えられない)。
 */
void AppendRollback::rollback() const
{
    std::error_code ec;
    if (!this->existed) {
        // リンク先の無いシンボリックリンクに追記するとリンク先にファイルができるので、リンクではなく実体を消す
        const auto real_path = std::filesystem::canonical(this->path, ec);
        std::filesystem::remove(ec ? this->path : real_path, ec);
        return;
    }

    if (this->size_before) {
        std::filesystem::resize_file(this->path, *this->size_before, ec);
    }
}

/*!
 * @brief 読み取った行を、システムのエンコーディングに変換する
 * @param line_buf 読み取った行 (改行は含まない)
 * @return 変換した行
 * @details 日本語版では、内部の文字コードでない行は推定して変換し、
 * 波ダッシュ「〜」なども同梱のデータと同じ全角チルダ「～」などにそろえる (normalize_to_ms_characters())。
 */
std::string convert_read_line(std::string line_buf)
{
#ifdef JP
    // 旧版の文字コードから内部の文字コード (UTF-8) に変換すると長くなるので、バッファを書き換えずに変換した文字列を返す
    auto line = guess_convert_to_system_encoding(std::move(line_buf));
    normalize_to_ms_characters(line);
    return line;
#else
    return line_buf;
#endif
}

/*!
 * @brief ストリームから改行かEOFまでの文字列を読み取り、システムのエンコーディングに変換した結果を返す
 *
 * @param is 入力のストリーム
 * @return 読み取った文字列 (改行は含まない)。1バイトも読み取らずストリームの終端に達した場合はtl::nullopt
 * @details
 * 行の途中に '\0' があれば、そこで行を切り、その行の残りは読み捨てる。
 * '\0' で始まる行は空の行になる (読み飛ばさないので、行の数は変わらない)。
 */
static tl::optional<std::string> read_line(std::istream &is)
{
    std::string line_buf;
    if (!std::getline(is, line_buf)) {
        return tl::nullopt;
    }

    // '\0' から後ろは、改行まで一度読んでから切り捨てる
    if (const auto nul_pos = line_buf.find('\0'); nul_pos != std::string::npos) {
        line_buf.resize(nul_pos);
    }

    return convert_read_line(std::move(line_buf));
}

/*!
 * @brief 読み取った行を、表示できる形にそろえて最大n-1バイトまでに収める
 * @param sv 読み取った行 (read_line() の結果。'\0' から後ろは除いてある)
 * @param n 文字列の最大サイズ (angband_fgets() を参照)
 * @return そろえた行
 */
static std::string format_read_line(std::string_view sv, size_t n)
{
    // Reserve for null termination
    --n;

    std::string str;
    size_t width = 0; // str の表示幅。タブは表示幅で 8 桁ごとにそろえる

    for (size_t i = 0; i < sv.length();) {
        const auto c = sv[i];
        if (c == '\t') {
            constexpr auto tab_width = 8;
            if (str.length() + tab_width >= n) {
                break;
            }

            const auto space_count = tab_width - (width % tab_width);
            str.append(space_count, ' ');
            width += space_count;
            i++;
        } else if (is_mb_char_lead(c)) {
            // 後続のバイトが欠けた文字や、n バイトに収まらない文字は取り込まずに終える
            const auto char_length = mb_char_length_at(sv, i);
            if ((char_length == 1) || (str.length() + char_length > n)) {
                break;
            }

            const auto ch = sv.substr(i, char_length);
            str.append(ch);
            width += str_display_width(ch);
            i += char_length;
        } else {
            // 表示できない 1 バイトの文字は ? に置き換える
            str.push_back(is_printable_single_byte_char(c) ? c : '?');
            width++;
            i++;
        }

        if (str.length() >= n) {
            break;
        }
    }

    return str;
}

/*!
 * @brief ストリームから1行読み込む
 *
 * ストリームから1行読み込み、読み込んだ文字列に以下の処理を行い最大n-1バイトまでの文字列を返す。
 * - タブをスペースに変換する (表示幅で 8 桁ごとにそろえる)
 * - プリント可能文字以外を'?'に変換する
 * - 行末の改行を削除する
 *
 * 日本語版ではさらに以下の処理も行う。
 * - 文字コードをシステムの文字コードに変換する
 * - 波ダッシュ「〜」などを、同梱のデータと同じ全角チルダ「～」などにそろえる (normalize_to_ms_characters())。
 *   読んだ行を書き戻すと、コメントなどの行でもそろえた文字になる
 * - 多バイト文字の先頭バイトだけが残らないようにする
 *
 * 読み込んだ行で上記の変換を行いn-1バイトを超えた分は読み捨てられる。
 *
 * @param is 入力のストリーム
 * @param n 読み込む文字列の最大サイズ。
 * 呼び出し側で終端文字を扱う可能性を考慮し、文字列長としては最大n-1バイトまでの文字列を返す。
 * デフォルト引数（std::string::npos）の場合は巨大な値であるため実質的にサイズ制限なし。
 * @return 読み取った文字列。1バイトも読み取らずストリームの終端に達した場合はtl::nullopt
 */
tl::optional<std::string> angband_fgets(std::istream &is, size_t n)
{
    const auto line = read_line(is);
    if (!line) {
        return tl::nullopt;
    }

    return format_read_line(*line, n);
}

/*!
 * @brief ストリームの残りの行を、文字コードの変換だけをして読む
 * @param is 入力のストリーム
 * @return 読んだ行 (改行は含まない)
 * @details angband_fgets() と同じく文字コードを変換するが、タブの展開や表示できない文字の置き換え、
 * 長さの制限、'\0' での切り捨てはしない。読んだ行をファイルに書き戻すときや、エディタで編集するときに使う。
 */
std::vector<std::string> read_converted_lines(std::istream &is)
{
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(is, line)) {
        lines.push_back(convert_read_line(std::move(line)));
    }

    return lines;
}

/*!
 * @brief 書き戻すための一時ファイルの名前を選ぶ
 * @param path 書き戻すファイルのパス
 * @return 同じディレクトリにある、まだ無いファイルのパス。選べなければ nullopt
 * @details 利用者のファイルを上書きしないよう、無い名前を選ぶ。
 */
static tl::optional<std::filesystem::path> find_unused_temp_path(const std::filesystem::path &path)
{
    constexpr auto max_attempts = 100;
    for (auto i = 0; i < max_attempts; i++) {
        auto temp_path = path;
        temp_path += fmt::format(".tmp{}", i);
        // リンク先の無いシンボリックリンクも、置き換えると設定ファイルがリンクになるので、使っている名前として扱う
        std::error_code ec;
        if (std::filesystem::symlink_status(temp_path, ec).type() == std::filesystem::file_type::not_found) {
            return temp_path;
        }
    }

    return tl::nullopt;
}

/*!
 * @brief 開いたファイルに行を書いて閉じる
 * @param ofs 書くファイルのストリーム
 * @param lines 書く行 (改行は含まない)
 * @return 書いて閉じられたら true
 */
static bool write_lines(std::ofstream &ofs, const std::vector<std::string> &lines)
{
    for (const auto &line : lines) {
        ofs << line << '\n';
    }

    ofs.close();
    return static_cast<bool>(ofs);
}

/*!
 * @brief 行をファイルに書き戻す
 * @param path 書き戻すファイルのパス (先頭の「~」は path_parse() で展開する)
 * @param lines 書き戻す行 (改行は含まない)
 * @return 書き戻した結果
 * @details 途中で書き込めなくなっても元のファイルの行が欠けないよう、同じディレクトリの一時ファイルに書いてから置き換える。
 * 置き換えても、直接書き戻していたときと同じになるようにする。
 * - 書き込めないファイル (読み取り専用など) は書き戻さない (置き換えるとディレクトリが書き込めれば書けてしまう)
 * - シンボリックリンクはリンクのまま残し、リンク先を置き換える。リンク先を解決できなければ書き戻さない
 * - 置き換えたファイルの権限は元のファイルにそろえる (書いた行をほかの利用者から読めないよう、書く前にそろえる。
 *   一時ファイルを作ってからそろえるまでの間に、ほかの利用者が開いた場合は防げない)
 *
 * 置き換えられなければ (Windows でほかのプロセスが開いているときなど)、元のファイルに直接書き戻す
 * (このときは、途中で書き込めなくなると行が欠ける)。
 *
 * 別のファイルで置き換えるので、元のファイルの持ち主・ACL・拡張属性・ハードリンクは保たない。
 * 設定ファイルは利用者が自分のディレクトリに持つものなので、これらは扱わない。
 */
WriteBackResult write_back_lines(const std::filesystem::path &path, const std::vector<std::string> &lines)
{
    auto target_path = path_parse(path);
    std::error_code ec;
    // canonical() はドライブによっては (Windows の一部のネットワークドライブなど) 失敗するので、シンボリックリンクのときだけ使う
    if (std::filesystem::is_symlink(std::filesystem::symlink_status(target_path, ec))) {
        target_path = std::filesystem::canonical(target_path, ec);
        if (ec) {
            return WriteBackResult::CANNOT_OPEN;
        }
    }

    // 書き込めるかを、中身を変えずに追記のモードで開いて確かめる
    if (!std::ofstream(target_path, std::ios::app)) {
        return WriteBackResult::CANNOT_OPEN;
    }

    const auto temp_path = find_unused_temp_path(target_path);
    if (!temp_path) {
        return WriteBackResult::CANNOT_OPEN;
    }

    std::ofstream ofs(*temp_path);
    if (!ofs) {
        return WriteBackResult::CANNOT_OPEN;
    }

    // 権限を写せなくても、書き戻す内容は同じなので置き換える
    if (const auto status = std::filesystem::status(target_path, ec); !ec) {
        std::filesystem::permissions(*temp_path, status.permissions(), ec);
    }

    if (!write_lines(ofs, lines)) {
        std::filesystem::remove(*temp_path, ec);
        return WriteBackResult::CANNOT_WRITE;
    }

    std::filesystem::rename(*temp_path, target_path, ec);
    if (!ec) {
        return WriteBackResult::SUCCESS;
    }

    // Windows では、ほかのプロセス (ウイルス対策ソフトやエディタなど) が開いていると置き換えられないことがある。
    // そのときは、書き戻せなくならないよう、置き換える前と同じく元のファイルに直接書き戻す
    std::filesystem::remove(*temp_path, ec);
    std::ofstream direct_ofs(target_path);
    return write_lines(direct_ofs, lines) ? WriteBackResult::SUCCESS : WriteBackResult::CANNOT_WRITE;
}

/*
 * Several systems have no "O_BINARY" flag
 */
#ifndef O_BINARY
#define O_BINARY 0
#endif /* O_BINARY */

/*!
 * @brief OSごとの差異を吸収してファイルを削除する
 * @param file ファイルの相対パスまたは絶対パス
 */
void fd_kill(const std::filesystem::path &path)
{
    const auto &parsed_path = path_parse(path);

    std::error_code ec;
    std::filesystem::remove(parsed_path, ec);
}

/*!
 * @brief OSごとの差異を吸収してファイルを移動する
 * @param path_from 移動元のファイルの相対パスまたは絶対パス
 * @param path_to 移動先のファイルの相対パスまたは絶対パス
 */
void fd_move(const std::filesystem::path &path_from, const std::filesystem::path &path_to)
{
    const auto &abs_path_from = path_parse(path_from);
    const auto &abs_path_to = path_parse(path_to);

    std::error_code ec;
    std::filesystem::rename(abs_path_from, abs_path_to, ec);
}

/*!
 * @brief OSごとの差異を吸収してファイルを作成する
 * @param path 作成先ファイルの相対パスまたは絶対パス
 * @param can_write_group グループに書き込みを許可するか否か
 */
int fd_make(const std::filesystem::path &path, bool can_write_group)
{
    const auto permission = can_write_group ? 0644 : 0664;
    const auto &parsed_path = path_parse(path);
    return FD_SYS_OPEN(parsed_path.string().data(), O_CREAT | O_EXCL | O_WRONLY | O_BINARY, permission);
}

/*
 * @brief OSごとの差異を吸収してファイルを開く
 * @param path ファイルの相対パスまたは絶対パス
 * @param mode ファイルのオープンモード (読み書き、Append/Trunc等)
 */
int fd_open(const std::filesystem::path &path, int mode)
{
    const auto &path_abs = path_parse(path);
    return FD_SYS_OPEN(path_abs.string().data(), mode | O_BINARY, 0);
}

/*
 * Hack -- attempt to lock a file descriptor
 *
 * Legal lock types -- F_UNLCK, F_RDLCK, F_WRLCK
 */
errr fd_lock(int fd, int what)
{
    what = what ? what : 0;
    if (fd < 0) {
        return -1;
    }

#if defined(SET_UID) && defined(LOCK_UN) && defined(LOCK_EX)
    if (what == F_UNLCK) {
        (void)flock(fd, LOCK_UN);
    } else {
        if (flock(fd, LOCK_EX) != 0) {
            return 1;
        }
    }
#endif

    return 0;
}

/*
 * Hack -- attempt to seek on a file descriptor
 */
errr fd_seek(int fd, uint32_t n)
{
    if (fd < 0) {
        return -1;
    }

    // 指定する位置は 32bit に収まる。失敗は負なので、戻った値をその幅へ狭めてから比べる。
    const auto position = FD_SYS_LSEEK(fd, n, SEEK_SET);
    if ((position < 0) || (static_cast<uint32_t>(position) != n)) {
        return 1;
    }

    return 0;
}

/*!
 * @brief ファイル記述子の指すファイルの大きさを求める
 * @param fd ファイル記述子
 * @return 大きさ (バイト数)。求められないときは tl::nullopt
 * @details ファイルの位置は末尾に移るので、読み書きする前に fd_seek() で戻す。
 * ここで扱うファイルの大きさは 32bit に収まる。lseek の戻りがそれより広いときは、下位 32bit だけを返す。
 */
tl::optional<uint32_t> fd_size(int fd)
{
    if (fd < 0) {
        return tl::nullopt;
    }

    const auto size = FD_SYS_LSEEK(fd, 0, SEEK_END);
    if (size < 0) {
        return tl::nullopt;
    }

    return static_cast<uint32_t>(size);
}

/*
 * Hack -- attempt to read data from a file descriptor
 */
errr fd_read(int fd, char *buf, uint32_t n)
{
    if (fd < 0) {
        return -1;
    }
#ifndef SET_UID
    while (n >= 16384) {
        if (FD_SYS_READ(fd, buf, 16384) != 16384) {
            return 1;
        }

        buf += 16384;
        n -= 16384;
    }
#endif

    if (FD_SYS_READ(fd, buf, n) != (int)n) {
        return 1;
    }

    return 0;
}

/*
 * Hack -- Attempt to write data to a file descriptor
 */
errr fd_write(int fd, concptr buf, uint32_t n)
{
    if (fd < 0) {
        return -1;
    }

#ifndef SET_UID
    while (n >= 16384) {
        if (FD_SYS_WRITE(fd, buf, 16384) != 16384) {
            return 1;
        }

        buf += 16384;
        n -= 16384;
    }
#endif

    if (FD_SYS_WRITE(fd, buf, n) != (int)n) {
        return 1;
    }

    return 0;
}

/*
 * Hack -- attempt to close a file descriptor
 */
errr fd_close(int fd)
{
    if (fd < 0) {
        return -1;
    }

    (void)FD_SYS_CLOSE(fd);
    return 0;
}

#if defined(JP) && !defined(_WIN32)
/*!
 * @brief 旧版の名前のファイルを、今の名前に付け替える
 * @param path 今の名前のファイルのパス
 * @return 旧名のファイルを引き継いだときは、読み書きに使うファイルのパス (付け替えたら path、付け替えに失敗したら旧名のファイルのパス。
 * 付け替えに失敗した後に今の名前のファイルができていれば path)。
 * 旧名のファイルが無いとき、今の名前のファイルがあるとき、それを確かめられないときは tl::nullopt
 * @details 内部の文字コードが EUC-JP の版は、プレイヤー名から作るファイル (セーブファイル・日記) の名前に、
 * 名前を EUC-JP にしたバイト列を使っていた。path のファイルが無く、名前を EUC-JP にしたファイル (旧名) があれば、
 * 旧名のファイルを path に付け替える。旧名を作る変換は、EUC-JP の版が UTF-8 の入力から名前を作る変換 (utf8_to_euc()) と同じにする。
 */
tl::optional<std::filesystem::path> rename_legacy_named_file(const std::filesystem::path &path)
{
    const auto filename = path.filename().string();
    const auto legacy_filename = utf8_to_euc(filename);
    if (!legacy_filename || (*legacy_filename == filename)) {
        return tl::nullopt;
    }

    // 今の名前のファイルがあるか確かめられなければ、上書きしないよう付け替えない
    std::error_code ec;
    const auto path_exists = std::filesystem::exists(path, ec);
    if (ec || path_exists) {
        return tl::nullopt;
    }

    const auto legacy_path = path.parent_path() / *legacy_filename;
    if (!std::filesystem::exists(legacy_path, ec)) {
        return tl::nullopt;
    }

    std::filesystem::rename(legacy_path, path, ec);
    if (!ec) {
        return path;
    }

    // 同じ名前で動いている別のプロセスが先に付け替えたこともあるので、付け替えに失敗したら確かめ直す。
    // 今の名前のファイルがあればそれを使い、旧名のファイルが残っているときだけ旧名のファイルを使う
    if (std::filesystem::exists(path, ec)) {
        return path;
    }

    if (std::filesystem::exists(legacy_path, ec)) {
        return legacy_path;
    }

    return tl::nullopt;
}
#endif
