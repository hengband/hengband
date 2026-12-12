#pragma once
/*!
 * @file main-win-lib-directory.h
 * @date 2026/12/11
 * @author Hourier
 * @brief lib 以下のディレクトリを確かめる順番と、無いときの扱い
 * @details windows.h はここには置かない。ディレクトリの作成と終了は validate() が行う。
 */

#include <array>
#include <string_view>

//! lib の確認で区別するディレクトリ
enum class LibDirectory {
    Lib,
    Apex,
    Bone,
    Data,
    File,
    Help,
    Info,
    Pref,
    Save,
    User,
    Xtra,
    Graf,
    Sound,
    Music,
};

//! どのディレクトリを、無いときに必須とするか
struct DirectoryRequirement {
    LibDirectory directory = LibDirectory::Lib;
    bool vital = false;

    void validate() const;
};

//! xtra の下に作るディレクトリの名前と、無いときに必須とするか
struct XtraDirectory {
    LibDirectory directory = LibDirectory::Graf;
    std::string_view name;
    bool vital = false;

    void validate() const;
};

//! edit の有無から、lib 以下を確かめる順番を決める
class LibDirectoryPlan {
public:
    explicit LibDirectoryPlan(const bool edit_exists);

    static DirectoryRequirement lib_directory();
    static std::string_view news_file_name();
    std::array<DirectoryRequirement, 10> subdirectories() const;
    std::array<XtraDirectory, 3> xtra_directories() const;

private:
    bool edit_directory_exists;
};

//! ディレクトリが無いときの扱い
enum class MissingDirectoryAction {
    Keep,
    Create,
    QuitMissing,
};

//! ディレクトリがあるかと、必須かから、作るか終了するかを決める
class MissingDirectory {
public:
    MissingDirectory(const bool exists, const bool vital);

    MissingDirectoryAction action() const;

private:
    bool directory_exists;
    bool required;
};
