/*!
 * @file main-win-init-stuff.cpp
 * @date 2026/12/05
 * @author Hourier
 * @brief 実行ファイルの場所から lib を用意し、キー配列とシステムの名前を決める
 */

#include "main-win/main-win-init-stuff.h"
#include "io/files-util.h"
#include "locale/language-switcher.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-keyboard.h"
#include "main-win/main-win-module-path.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndproc.h"
#include "main/angband-initializer.h"
#include "system/system-variables.h"
#include "term/z-util.h"
#include "util/angband-files.h"
#include <direct.h>
#include <filesystem>
#include <fmt/format.h>
#include <string>
#include <string_view>

/*!
 * @brief ディレクトリがあることを確かめる
 * @param s 確かめるパス
 * @param vital 無いときに作らず終了する
 * @details 既にあれば何もしない。vital なら無い時点で終了する。そうでなければ作り、作れなければ終了する。
 */
static void validate_dir(const std::filesystem::path &s, const bool vital)
{
    if (std::filesystem::is_directory(s)) {
        return;
    }

    const auto &dir = s.string();
    if (vital) {
        quit(fmt::format(_("必要なディレクトリ[{}]が見あたりません。", "Cannot find required directory:\n{}"), dir));
    } else if (mkdir(dir.data())) {
        quit(fmt::format("Unable to create directory:\n{}", dir));
    }
}

/*!
 * @brief 実行ファイルの場所から lib を用意し、キー配列とシステムの名前を決める
 * @details モジュールパスを取得できなければ終了する。取得できたら ini と lib を決める。lib 以下のディレクトリを確かめ、news を確かめる。
 * edit が無ければ data は必須にし、あれば data が無くても作る。
 * 特殊キーと、修飾キーがあってもマクロにしないキーを立てる。
 * ANGBAND_SYS は "win" にし、ANGBAND_KEYBOARD はキーボードの種別名にする。
 */
void init_stuff()
{
    char path[MAIN_WIN_MAX_PATH];
    const auto path_len = GetModuleFileNameA(hInstance, path, MAIN_WIN_MAX_PATH);
    if (path_len == 0) {
        quit(_("実行ファイルのパスを取得できません。", "Cannot get the executable path."));
    }

    const ModulePath module_path(std::string_view(path, path_len));
    path_ini_file = module_path.ini_file();

    const auto lib_directory = module_path.lib_directory();
    validate_dir(lib_directory, true);
    init_file_paths(lib_directory);
    validate_dir(ANGBAND_DIR_APEX, false);
    validate_dir(ANGBAND_DIR_BONE, false);
    if (!is_directory(ANGBAND_DIR_EDIT)) {
        validate_dir(ANGBAND_DIR_DATA, true);
    } else {
        validate_dir(ANGBAND_DIR_DATA, false);
    }

    validate_dir(ANGBAND_DIR_FILE, true);
    validate_dir(ANGBAND_DIR_HELP, false);
    validate_dir(ANGBAND_DIR_INFO, false);
    validate_dir(ANGBAND_DIR_PREF, true);
    validate_dir(ANGBAND_DIR_SAVE, false);
    validate_dir(ANGBAND_DIR_USER, true);
    validate_dir(ANGBAND_DIR_XTRA, true);
    const auto path_news = path_build(ANGBAND_DIR_FILE, _("news_j.txt", "news.txt"));
    validate_file(path_news);

    ANGBAND_DIR_XTRA_GRAF = path_build(ANGBAND_DIR_XTRA, "graf");
    validate_dir(ANGBAND_DIR_XTRA_GRAF, true);

    ANGBAND_DIR_XTRA_SOUND = path_build(ANGBAND_DIR_XTRA, "sound");
    validate_dir(ANGBAND_DIR_XTRA_SOUND, false);

    ANGBAND_DIR_XTRA_MUSIC = path_build(ANGBAND_DIR_XTRA, "music");
    validate_dir(ANGBAND_DIR_XTRA_MUSIC, false);

    for (const auto key : special_key_list) {
        special_key[key] = true;
    }

    for (const auto key : ignore_key_list) {
        ignore_key[key] = true;
    }

    ANGBAND_SYS = "win";
    const auto keyboard_type = GetKeyboardType(0);
    const auto keyboard_subtype = GetKeyboardType(1);
    const KeyboardName keyboard_name(keyboard_type, keyboard_subtype);
    ANGBAND_KEYBOARD = keyboard_name.name();
}
