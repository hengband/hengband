/*!
 * @brief 実行ファイルのパスから ini と lib を決める処理のテスト
 * @details ウィンドウは使わない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-module-path.h"

#include <doctest/doctest.h>

#include <string>

TEST_CASE("Module path turns the executable into an ini file and a lib directory")
{
    const ModulePath module_path("C:\\foo\\Hengband.exe");
    CHECK_EQ(module_path.ini_file(), std::string("C:\\foo\\Hengband.INI"));
    CHECK_EQ(module_path.lib_directory(), std::string("C:\\foo\\lib\\"));
}

TEST_CASE("Module path rewrites the last four characters and not an earlier dot")
{
    const ModulePath module_path("C:\\foo.bar\\Hengband.exe");
    CHECK_EQ(module_path.ini_file(), std::string("C:\\foo.bar\\Hengband.INI"));
    CHECK_EQ(module_path.lib_directory(), std::string("C:\\foo.bar\\lib\\"));
}

TEST_CASE("Module path without a backslash keeps the first character")
{
    const ModulePath module_path("Hengband.exe");
    CHECK_EQ(module_path.ini_file(), std::string("Hengband.INI"));
    CHECK_EQ(module_path.lib_directory(), std::string("Hlib\\"));
}

TEST_CASE("Module path does not treat a leading backslash as a separator")
{
    const ModulePath module_path("\\Hengband.exe");
    CHECK_EQ(module_path.lib_directory(), std::string("\\lib\\"));
}

TEST_CASE("Module path treats only backslash as a directory separator")
{
    const ModulePath module_path("C:/foo/Hengband.exe");
    CHECK_EQ(module_path.ini_file(), std::string("C:/foo/Hengband.INI"));
    CHECK_EQ(module_path.lib_directory(), std::string("Clib\\"));
}

#endif
