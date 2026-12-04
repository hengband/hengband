#pragma once
/*!
 * @file main-win-module-path.h
 * @brief 実行ファイルのパスから、ini と lib ディレクトリを決める
 * @details windows.h はここには置かない。GetModuleFileNameA は呼び出し側に残す。
 */

#include <string>
#include <string_view>

//! 実行ファイルのパスから、ini ファイルと lib ディレクトリを決める
class ModulePath {
public:
    explicit ModulePath(std::string_view file_path);

    std::string ini_file() const;
    std::string lib_directory() const;

private:
    std::string module_file;
};
