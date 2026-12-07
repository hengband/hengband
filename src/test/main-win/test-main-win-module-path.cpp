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

TEST_CASE("Module path keeps a path shorter than four characters")
{
    const ModulePath empty_path("");
    CHECK_EQ(empty_path.ini_file(), std::string(""));
    CHECK_EQ(empty_path.lib_directory(), std::string(""));

    const ModulePath one("a");
    CHECK_EQ(one.ini_file(), std::string("a"));
    CHECK_EQ(one.lib_directory(), std::string("alib\\"));

    const ModulePath two("ab");
    CHECK_EQ(two.ini_file(), std::string("ab"));
    CHECK_EQ(two.lib_directory(), std::string("alib\\"));

    const ModulePath three("abc");
    CHECK_EQ(three.ini_file(), std::string("abc"));
    CHECK_EQ(three.lib_directory(), std::string("alib\\"));
}

#endif
