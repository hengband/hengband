/*!
 * @file main-win-init-stuff.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief 実行ファイルの場所から lib を用意し、キー配列とシステムの名前を決める
 */

#include "main-win/main-win-init-stuff.h"
#include "io/files-util.h"
#include "locale/language-switcher.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-game-main.h"
#include "main-win/main-win-initialization.h"
#include "main-win/main-win-keyboard.h"
#include "main-win/main-win-lib-directory.h"
#include "main-win/main-win-macro-key.h"
#include "main-win/main-win-module-path.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-utils.h"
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
    const MissingDirectory missing(std::filesystem::is_directory(s), vital);
    switch (missing.action()) {
    case MissingDirectoryAction::Keep:
        return;
    case MissingDirectoryAction::QuitMissing: {
        const auto &dir = s.string();
        quit(fmt::format(_("必要なディレクトリが見あたりません:\n{}", "Cannot find required directory:\n{}"), dir));
        return;
    }
    case MissingDirectoryAction::Create: {
        const auto &dir = s.string();
        if (mkdir(dir.data())) {
            quit(fmt::format(_("ディレクトリを作成できません:\n{}", "Unable to create directory:\n{}"), dir));
        }
        return;
    }
    }
}

/*!
 * @brief 計画にあるサブディレクトリを確かめる
 * @details lib そのものと、graf、sound、music はここでは確かめない。
 */
void DirectoryRequirement::validate() const
{
    switch (this->directory) {
    case LibDirectory::Lib:
        return;
    case LibDirectory::Apex:
        validate_dir(ANGBAND_DIR_APEX, this->vital);
        return;
    case LibDirectory::Bone:
        validate_dir(ANGBAND_DIR_BONE, this->vital);
        return;
    case LibDirectory::Data:
        validate_dir(ANGBAND_DIR_DATA, this->vital);
        return;
    case LibDirectory::File:
        validate_dir(ANGBAND_DIR_FILE, this->vital);
        return;
    case LibDirectory::Help:
        validate_dir(ANGBAND_DIR_HELP, this->vital);
        return;
    case LibDirectory::Info:
        validate_dir(ANGBAND_DIR_INFO, this->vital);
        return;
    case LibDirectory::Pref:
        validate_dir(ANGBAND_DIR_PREF, this->vital);
        return;
    case LibDirectory::Save:
        validate_dir(ANGBAND_DIR_SAVE, this->vital);
        return;
    case LibDirectory::User:
        validate_dir(ANGBAND_DIR_USER, this->vital);
        return;
    case LibDirectory::Xtra:
        validate_dir(ANGBAND_DIR_XTRA, this->vital);
        return;
    case LibDirectory::Graf:
    case LibDirectory::Sound:
    case LibDirectory::Music:
        return;
    }
}

/*!
 * @brief xtra の下のパスを決め、対応する置き場へ代入してから確かめる
 */
void XtraDirectory::validate() const
{
    const auto built = path_build(ANGBAND_DIR_XTRA, this->name);
    switch (this->directory) {
    case LibDirectory::Graf:
        Graphics::get_instance().set_tile_directory(built);
        validate_dir(built, this->vital);
        return;
    case LibDirectory::Sound:
        AngbandSound::get_instance().set_directory(built);
        validate_dir(built, this->vital);
        return;
    case LibDirectory::Music:
        AngbandMusic::get_instance().set_directory(built);
        validate_dir(built, this->vital);
        return;
    case LibDirectory::Lib:
    case LibDirectory::Apex:
    case LibDirectory::Bone:
    case LibDirectory::Data:
    case LibDirectory::File:
    case LibDirectory::Help:
    case LibDirectory::Info:
    case LibDirectory::Pref:
    case LibDirectory::Save:
    case LibDirectory::User:
    case LibDirectory::Xtra:
        return;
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
    const auto path_len = GetModuleFileNameA(AngbandProcess::get_instance().handle(), path, MAIN_WIN_MAX_PATH);
    if (path_len == 0) {
        quit(_("実行ファイルのパスを取得できません。", "Cannot get the executable path."));
    }

    const ModulePath module_path(std::string_view(path, path_len));
    set_ini_path(module_path.ini_file());

    const auto lib_directory = module_path.lib_directory();
    validate_dir(lib_directory, LibDirectoryPlan::lib_directory().vital);
    init_file_paths(lib_directory);
    const auto edit_exists = is_directory(ANGBAND_DIR_EDIT);
    const LibDirectoryPlan plan(edit_exists);
    for (const auto &requirement : plan.subdirectories()) {
        requirement.validate();
    }

    const auto path_news = path_build(ANGBAND_DIR_FILE, LibDirectoryPlan::news_file_name());
    validate_file(path_news);
    for (const auto &requirement : plan.xtra_directories()) {
        requirement.validate();
    }

    MacroKeyTable::get_instance().load();

    ANGBAND_SYS = "win";
    const auto keyboard_type = GetKeyboardType(0);
    const auto keyboard_subtype = GetKeyboardType(1);
    const KeyboardName keyboard_name(keyboard_type, keyboard_subtype);
    ANGBAND_KEYBOARD = keyboard_name.name();
}
