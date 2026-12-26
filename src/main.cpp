/*!
 * @file main.cpp
 * @brief Unix 系のエントリポイント
 *
 * @details
 *
 * Copyright (c) Hengband Dev Team, 2000 - 2026
 *
 * 【全体の概要】
 * このファイルは、変愚蛮怒およびそのフォークを Unix/Linux 環境で動作させるための Unix/Linux 固有部分を実装する。
 * ゲームエンジンや DirectX のような、現在では一般的となっている描画ライブラリは使用していない。
 *
 * 【ライセンス条項】
 * Moria/Angband使用許諾
 * Copyright (c) 1997 Ben Harrison, Skirmantas Kligys, and others
 *
 * This software may be copied and distributed for educational, research,
 * and not for profit purposes provided that this copyright and statement
 * are included in all such copies.  Other copyrights may also apply.
 *
 * このソフトウェアは教育や研究のためならば、そして利益を目的としないのならば複写および配布してよい。
 * ただし、配布する全てのコピーにこの著作権表記と使用許諾文章が記載されていなければならない。
 * この表記に加えて別の著作権も適用する事ができる。
 *
 * 【コンパイル】
 * このファイルで変愚蛮怒およびそのフォークをコンパイルするには、GCC・Clang を利用する必要がある。
 * MSVC・Borland 系コンパイラなどでは、API の一部が正しく解釈されない可能性がある (未検証)。
 * 公式のコンパイル環境は、本記事執筆時点で GitHub Runners の仮想環境 GCC 16 / Clang 21 / Apple Clang 21 である。
 * この環境には専用のプロジェクトファイル群 (configure.ac 他) と、プリコンパイル済ヘッダ (stdafx.h) を含む。
 * GitHub Runners は時間と共にバージョンアップされ、また仮想環境定義 (GitHub Actions) もソースコードとは別に保守される。
 * このため、最新のビルド環境は最新の Pull Request マージ記録を確認すること。
 * GitHub リポジトリ：https://github.com/hengband/hengband/
 *
 * 【フォーク元の開発者】
 * 原著作者 (Moria; written in VMS Pascal)：(The late) Robert Alan Koeneke, 1983
 * Unix版への移植 (UMoria; written in C)：James E. Wilson, 1987
 * Angband：Alex Cutler, Andy Astrand, 1990
 * PC Angband：Charles Teague, 1993
 * Zangband：Topi Ylinen, Robert Ruehlmann, Paul Sexton, Heino Vander Sanden, and others, 1994
 * Angband Windows版：
 * Ben Harrison (benh@phial.com),
 * Skirmantas Kligys (kligys@scf.usc.edu),
 * Ross E. Becker (beckerr@cis.ohio-state.edu),
 * Chris R. Martin (crm7479@tam2000.tamu.edu), and others, 1997
 */

#include "bot/bot-control-server.h"
#include "core/asking-player.h"
#include "core/game-play.h"
#include "core/scores.h"
#include "game-option/runtime-arguments.h"
#include "headless-term/headless-term.h"
#include "io/files-util.h"
#include "io/record-play-movie.h"
#include "io/signal-handlers.h"
#include "io/uid-checker.h"
#include "locale/character-encoding.h"
#include "locale/multibyte-char.h"
#include "main-cap.h"
#include "main-gcu.h"
#include "main-unix/unix-user-ids.h"
#include "main-x11.h"
#include "main/angband-initializer.h"
#include "player/process-name.h"
#include "system/angband-version.h"
#include "system/angband.h"
#include "system/player-type-definition.h"
#include "system/system-variables.h"
#include "term/gameterm.h"
#include "term/term-color-types.h"
#include "util/angband-files.h"
#include "util/string-processor.h"
#include "view/display-scores.h"
#include "wizard/spoiler-util.h"
#include "wizard/wizard-spoiler.h"
#include <cstring>
#include <filesystem>
#include <fmt/format.h>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

/*
 * Available graphic modes
 */
enum : byte {
    GRAPHICS_NONE = 0,
    GRAPHICS_ORIGINAL = 1,
    GRAPHICS_ADAM_BOLT = 2,
    GRAPHICS_HENGBAND = 3,
};

/*
 * Some machines have a "main()" function in their "main-xxx.c" file,
 * all the others use this file for their "main()" function.
 */

/*
 * A hook for "quit()".
 *
 * Close down, then fall back into "quit()".
 */
static void quit_hook(std::string_view s)
{
    /* Unused */
    (void)s;

    shutdown_bot_control_server();

    /* Scan windows */
    for (auto *term : angband_terms | std::views::reverse) {
        if (term == nullptr) {
            continue;
        }

        term_nuke(term);
    }
}

#ifdef PRIVATE_USER_PATH

/*
 * Create an ".angband/" directory in the users home directory.
 *
 * ToDo: Add error handling.
 * ToDo: Only create the directories when actually writing files.
 */
static void create_user_dir(void)
{
    // ホームディレクトリを決められない場合 (passwd に登録の無い UID で起動した場合など) は何も作らない。
    // 空のパスのまま進めると、カレントディレクトリに作ってしまう
    const auto &dirpath = path_parse(PRIVATE_USER_PATH);
    if (dirpath.empty()) {
        return;
    }

    const auto &dir_str = dirpath.string();
    mkdir(dir_str.data(), 0700);

    const auto &subdirpath = path_build(dirpath, VARIANT_NAME);
    const auto &subdir_str = subdirpath.string();
    mkdir(subdir_str.data(), 0700);
}

#endif /* PRIVATE_USER_PATH */

static void init_stuff()
{
    char libpath[1024]{};
    const auto tail = getenv("ANGBAND_PATH");
    strncpy(libpath, tail ? tail : DEFAULT_LIB_PATH, 511);
    if (!suffix(libpath, PATH_SEP)) {
        strcat(libpath, PATH_SEP);
    }

    init_file_paths(libpath);
}

/*
 * Handle a "-d<what>=<path>" option
 *
 * The "<what>" can be any string starting with the same letter as the
 * name of a subdirectory of the "lib" folder (i.e. "i" or "info").
 *
 * The "<path>" can be any legal path for the given system, and should
 * not end in any special path separator (i.e. "/tmp" or "~/.ang-info").
 */
static void change_path(concptr info)
{
    const auto s = angband_strchr(info, '=');

    /* Verify equal sign */
    if (!s) {
        quit(fmt::format("Try '-d<what>=<path>' not '-d{}'", info));
    }

    switch (tolower(info[0])) {
    case 'a':
        ANGBAND_DIR_APEX = s + 1;
        break;
    case 'f':
        ANGBAND_DIR_FILE = s + 1;
        break;
    case 'h':
        ANGBAND_DIR_HELP = s + 1;
        break;
    case 'i':
        ANGBAND_DIR_INFO = s + 1;
        break;
    case 'u':
        ANGBAND_DIR_USER = s + 1;
        break;
    case 'x':
        ANGBAND_DIR_XTRA = s + 1;
        break;
    case 'b':
        ANGBAND_DIR_BONE = s + 1;
        break;
    case 'd':
        ANGBAND_DIR_DATA = s + 1;
        break;
    case 'e':
        ANGBAND_DIR_EDIT = s + 1;
        break;
    case 's':
        ANGBAND_DIR_SAVE = s + 1;
        break;
    case 'z':
        ANGBAND_DIR_SCRIPT = s + 1;
        break;
    default:
        quit(fmt::format("Bad semantics in '-d{}'", info));
    }
}

static void display_usage(const char *program)
{
    /* Dump usage information */
    fmt::println("Usage: {} [options] [-- subopts]", program);
    puts("  -n       Start a new character");
    puts("  -f       Request fiddle mode");
    puts("  -w       Request wizard mode");
    puts("  -b       Request BGM mode");
    puts("  -v       Request sound mode");
    puts("  -g       Request graphics mode");
    puts("  -o       Request original keyset");
    puts("  -r       Request rogue-like keyset");
    puts("  -M       Request monochrome mode");
    puts("  -s<num>  Show <num> high scores");
    puts("  -u<who>  Use your <who> savefile");
    puts("  -m<sys>  Force 'main-<sys>.c' usage");
    puts("  -d<def>  Define a 'lib' dir sub-path");
    puts("  --output-spoilers");
    puts("           Output auto generated spoilers and exit");
    puts("  --bot-json-output[=path]");
    puts("           Output bot-readable JSON Lines snapshots before player input");
    puts("  --bot-json-timing");
    puts("           Enable emitter timing log beside the JSONL file (default: off; not for stdout)");
    puts("  --control-port=<port>");
    puts("           Listen on 127.0.0.1:<port> to be controlled by an external program");
    puts("  --fixed-seed=<seed>");
    puts("           Fix the initial random seed to make a playthrough reproducible");
    puts("  --headless");
    puts("           Use the terminal which has no real display and no real input");
    puts("           device (requires --control-port, conflicts with -s and -m)");
    puts("  --headless-term-count=<num>");
    puts("           Number of terminals the headless frontend creates (default 1)");
    puts("  --headless-term-size=<index>:<cols>x<rows>");
    puts("           Size of the terminal <index> the headless frontend creates");
    puts("           (default 80x24, can be repeated for each terminal)");
    puts("");

#ifdef USE_X11
    puts("  -mx11    To use X11");
    puts("  --       Sub options");
    puts("  -- -d    Set display name");
#ifdef USE_XFT
    puts("  -- -fb   Use bitmap fonts");
    puts("  -- -ft   Use TrueType fonts (default)");
#else
    puts("  -- -fb   Use bitmap fonts (default)");
    puts("  -- -ft   Use TrueType fonts (not available in this build)");
#endif
    puts("  -- -o    Request old 8x8 tile graphics");
    puts("  -- -a    Request Adam Bolt 16x16 tile graphics");
    puts("  -- -t    Request Original32 32x32 tile graphics (needs libpng)");
    puts("  -- -z    Double the map size with Original32 (implies -b)");
    puts("  -- -b    Request Bigtile graphics mode");
    puts("  -- -s    Turn off smoothscaling graphics");
    puts("  -- -n#   Number of terms to show (Ctrl+Alt+1-7 shows or hides sub-windows)");
    puts("");
#endif /* USE_X11 */

#ifdef USE_GCU
    puts("  -mgcu    To use GCU (GNU Curses)");
    puts("  --       Sub options");
    puts("  -- -o    old subwindow layout (no bigscreen)");
#endif /* USE_GCU */

#ifdef USE_CAP
    puts("  -mcap    To use CAP (\"Termcap\" calls)");
#endif /* USE_CAP */

    /* Actually abort the process */
    quit("");
}

/*
 * @brief 2文字以上のコマンドライン引数 (オプション)を解析する
 * @param opt コマンドライン引数
 * @param output_spoilers スポイラー出力モードが指定されたら true にする
 * @return Usageを表示する必要があるか否か
 */
static bool parse_long_opt(const char *opt, bool &output_spoilers)
{
    const std::string_view option(opt + 2);
    switch (parse_runtime_argument(option)) {
    case RuntimeArgumentResult::HANDLED:
        return false;
    case RuntimeArgumentResult::INVALID:
        return true;
    case RuntimeArgumentResult::NOT_HANDLED:
        break;
    }

    if (option != "output-spoilers") {
        return true;
    }

    output_spoilers = true;
    return false;
}

/*
 * @brief すべてのスポイラーを出力して終了する
 * @details -d で指定されたディレクトリを反映するため、すべてのコマンドライン引数を読み終えてから呼ぶ
 */
static void output_spoilers_and_quit()
{
    init_angband(p_ptr, true);
    switch (output_all_spoilers()) {
    case SpoilerOutputResultType::SUCCESSFUL:
        puts("Successfully created a spoiler file.");
        quit("");
        break;
    case SpoilerOutputResultType::FILE_OPEN_FAILED:
        quit("Cannot create spoiler file.");
        break;
    case SpoilerOutputResultType::FILE_CLOSE_FAILED:
        quit("Cannot close spoiler file.");
        break;
    default:
        break;
    }
}

/*
 * Simple "main" function for multiple platforms.
 *
 * Note the special "--" option which terminates the processing of
 * standard options.  All non-standard options (if any) are passed
 * directly to the "init_xxx()" function.
 */
int main(int argc, char *argv[])
{
    auto done = false;
    auto new_game = false;
    auto show_score = 0;
    std::string mstr;
    auto args = true;
    program_name = argv[0];

#ifdef SET_UID
    /* Default permissions on files */
    (void)umask(022);
#endif

    init_stuff();
    auto &ids = UnixUserIds::get_instance();
#ifdef SET_UID
    ids.set_user_id(getuid());
#ifdef VMS
    ids.mod_user_id(getgid() * 1000);
#endif

#if defined(SAFE_SETUID) && defined(_POSIX_SAVED_IDS)
    ids.set_effective_user_id(geteuid());
    ids.set_effective_group_id(getegid());
#endif

#endif /* SET_UID */

    safe_setuid_drop();
#ifdef SET_UID
    user_name(p_ptr->name, ids.get_user_id());
#ifdef PRIVATE_USER_PATH
    create_user_dir();
#endif /* PRIVATE_USER_PATH */
#endif /* SET_UID */

    auto browsing_movie = false;
    auto output_spoilers = false;
    for (auto i = 1; args && (i < argc); i++) {
        if (argv[i][0] != '-') {
            display_usage(argv[0]);
            continue;
        }

        auto is_usage_needed = false;
        switch (argv[i][1]) {
        case 'N':
        case 'n':
            new_game = true;
            break;
        case 'B':
        case 'b':
            arg_music = true;
            break;
        case 'V':
        case 'v':
            arg_sound = true;
            break;
        case 'G':
        case 'g':
            arg_graphics = GRAPHICS_ORIGINAL;
            break;
        case 'R':
        case 'r':
            arg_force_roguelike = true;
            break;
        case 'O':
        case 'o':
            arg_force_original = true;
            break;
        case 'S':
        case 's':
            show_score = atoi(&argv[i][2]);
            if (show_score <= 0) {
                show_score = 10;
            }

            break;
        case 'u':
        case 'U':
            if (!argv[i][2]) {
                is_usage_needed = true;
                break;
            }

            {
                // 内部の文字コードによらず前の版と同じ名前が入るよう、バイト数ではなく表示幅で切り詰める
                const std::string_view arg(&argv[i][2]);
#ifdef JP
                // UTF-8 として正しくないバイト列は旧版の文字コードとみなして推定し、読めないバイトは置き換えて変換する
                // 端末を作る前なので、変換に失敗すると警告を表示する guess_convert_to_system_encoding() は使わない
                auto name = is_utf8_str(arg) ? std::string(arg) : legacy_to_sys_replacing_invalid(arg, guess_legacy_encoding(arg));

                // 端末が入れた波ダッシュ「〜」なども、ゲームの中で入力した名前と同じ全角チルダ「～」などにそろえる。
                // 旧版の名前のセーブファイル (EUC-JP・Shift_JIS では同じバイト列) も、そろえた名前で引き継がれる
                normalize_to_ms_characters(name);
#else
                // Unix 版のフロントエンドは端末の入出力を UTF-8 として扱うので、引数も UTF-8 とみなしてシステムの文字コードに変換してから切り詰める。
                // UTF-8 として不正なバイト列は変換できないので、これまでどおりそのまま使う。
                const auto name = utf8_to_sys(arg).value_or(std::string(arg));
#endif
                angband_strcpy(p_ptr->name, str_prefix_by_width(name, PLAYER_NAME_MAX_WIDTH), sizeof(p_ptr->name));
                break;
            }
        case 'm':
            if (!argv[i][2]) {
                is_usage_needed = true;
                break;
            }

            mstr = &argv[i][2];
            break;
        case 'M':
            arg_monochrome = true;
            break;
        case 'd':
        case 'D':
            change_path(&argv[i][2]);
            break;
        case 'x':
            if (!argv[i][2]) {
                is_usage_needed = true;
                break;
            }

            prepare_browse_movie_with_path_build(&argv[i][2]);
            browsing_movie = true;
            break;
        case '-':
            if (argv[i][2] == '\0') {
                argv[i] = argv[0];
                argc = argc - i;
                argv = argv + i;
                args = false;
            } else {
                is_usage_needed = parse_long_opt(argv[i], output_spoilers);
            }

            break;
        default:
            is_usage_needed = true;
            break;
        }

        if (!is_usage_needed) {
            continue;
        }

        display_usage(argv[0]);
    }

    if (args) {
        argc = 1;
        argv[1] = nullptr;
    }

#ifdef PRIVATE_USER_PATH
    // ユーザーディレクトリを -du で指定せず、既定の場所 (~/.angband) のホームディレクトリも決められない場合は、
    // 設定やダンプの読み書きがすべて失敗するため、指定を促して終了する
    if (path_parse(ANGBAND_DIR_USER).empty()) {
        quit(fmt::format("Unable to locate the user directory '{}'. Please specify it with the -du option.", ANGBAND_DIR_USER.string()));
    }
#endif

    if (output_spoilers) {
        output_spoilers_and_quit();
    }

    // 実描画・実入力デバイスを持たない端末とは両立しないオプションを弾く。
    // -m<sys> はヘッドレス端末が選ばれる時点で参照される機会が無く、-s<num> の display_scores() は
    // 制御サーバの起動前に quit() する。どちらも無言で無視・終了すると、クライアントからは
    // 接続拒否としか見えないため、使い方の誤りとして標準エラー出力へ理由を出して終了する
    if (arg_headless) {
        if (!mstr.empty()) {
            quit("The --headless option cannot be used with the -m option.");
        }

        if (show_score > 0) {
            quit("The --headless option cannot be used with the -s option.");
        }
    }

    process_player_name(p_ptr, true);
    quit_aux = quit_hook;

    // 実描画・実入力デバイスを持たないため、-m の指定が無い時に暗黙で選ばれてはならない。
    // 明示的に指定された以上、初期化に失敗した時に他のモジュールへ切り替えるのも誤りなので即座に終了する
    if (arg_headless) {
        if (0 != init_headless_term()) {
            quit("Unable to prepare the headless terminal!");
        }

        done = true;
    }

#if defined(USE_X11) || defined(USE_GCU)
    std::vector<std::string> frontend_arguments;
    for (auto i = 1; (i < argc) && (argv[i] != nullptr); i++) {
        frontend_arguments.emplace_back(argv[i]);
    }
#endif

#ifdef USE_X11
    if (!done && (mstr.empty() || (mstr == "x11"))) {
        if (init_x11(frontend_arguments)) {
            ANGBAND_SYS = "x11";
            done = true;
        }
    }
#endif

#ifdef USE_GCU
    if (!done && (mstr.empty() || (mstr == "gcu"))) {
        if (init_gcu(frontend_arguments)) {
            ANGBAND_SYS = "gcu";
            done = true;
        }
    }
#endif

#ifdef USE_CAP
    if (!done && (mstr.empty() || (mstr == "cap"))) {
        if (init_cap()) {
            ANGBAND_SYS = "cap";
            done = true;
        }
    }
#endif

    if (!done) {
        quit("Unable to prepare any 'display module'!");
    }

    if (show_score > 0) {
        display_scores(0, show_score);
    }

    signals_init();

    // 端末が揃った後、最初のキー入力待ちより前に待ち受けを始める。
    // これにより起動直後の画面もクライアントから操作できる
    init_bot_control_server();

    {
        TermCenteredOffsetSetter tcos(MAIN_TERM_MIN_COLS, MAIN_TERM_MIN_ROWS);
        init_angband(p_ptr, false);

        // ヘッドレスではキーを押す相手が居らず、Windows版のヘッドレス起動 (run_headless_game())
        // にもこの待ちが無い。省くことで、同じキー列がプラットフォームを問わず同じ結果になる
        if (!arg_headless) {
            pause_line(MAIN_TERM_MIN_ROWS - 1);
        }
    }

    play_game(p_ptr, new_game, browsing_movie);
    quit("");
    return 0;
}
