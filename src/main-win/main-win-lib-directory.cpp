/*!
 * @file main-win-lib-directory.cpp
 * @brief lib 以下のディレクトリを確かめる順番と、無いときの扱い
 */

#include "main-win/main-win-lib-directory.h"
#include "locale/language-switcher.h"

/*!
 * @brief edit ディレクトリがあるかを覚える
 * @param edit_exists edit が既にある
 */
LibDirectoryPlan::LibDirectoryPlan(const bool edit_exists)
    : edit_directory_exists(edit_exists)
{
}

/*!
 * @brief lib ディレクトリそのものの確認を返す
 * @return lib は必須
 */
DirectoryRequirement LibDirectoryPlan::lib_directory()
{
    return { LibDirectory::Lib, true };
}

/*!
 * @brief news のファイル名を返す
 * @return 日本語版は news_j.txt、英語版は news.txt
 */
std::string_view LibDirectoryPlan::news_file_name()
{
    return _("news_j.txt", "news.txt");
}

/*!
 * @brief apex から xtra までの確認を、確かめる順に返す
 * @return edit が無ければ data は必須。あれば data は無くても作る
 * @details それ以外の必須かどうかは edit に依らない。順番は apex、bone、data、file、help、info、pref、save、user、xtra。
 */
std::array<DirectoryRequirement, 10> LibDirectoryPlan::subdirectories() const
{
    const auto data_is_vital = !this->edit_directory_exists;
    return { {
        { LibDirectory::Apex, false },
        { LibDirectory::Bone, false },
        { LibDirectory::Data, data_is_vital },
        { LibDirectory::File, true },
        { LibDirectory::Help, false },
        { LibDirectory::Info, false },
        { LibDirectory::Pref, true },
        { LibDirectory::Save, false },
        { LibDirectory::User, true },
        { LibDirectory::Xtra, true },
    } };
}

/*!
 * @brief graf、sound、music の確認を返す
 * @return graf は必須。sound と music は無くても作る
 */
std::array<XtraDirectory, 3> LibDirectoryPlan::xtra_directories() const
{
    return { {
        { LibDirectory::Graf, "graf", true },
        { LibDirectory::Sound, "sound", false },
        { LibDirectory::Music, "music", false },
    } };
}

/*!
 * @brief ディレクトリの有無と必須かを覚える
 * @param exists 既にディレクトリがある
 * @param vital 無いときに作らず終了する
 */
MissingDirectory::MissingDirectory(const bool exists, const bool vital)
    : directory_exists(exists)
    , required(vital)
{
}

/*!
 * @brief ディレクトリをそのままにするか、作るか、終了するかを返す
 * @return 既にあれば何もしない。無ければ、必須なら終了し、そうでなければ作る
 * @details 作成の失敗は見ない。
 */
MissingDirectoryAction MissingDirectory::action() const
{
    if (this->directory_exists) {
        return MissingDirectoryAction::Keep;
    }

    if (this->required) {
        return MissingDirectoryAction::QuitMissing;
    }

    return MissingDirectoryAction::Create;
}
