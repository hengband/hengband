/*!
 * @file main-win-module-path.cpp
 * @brief 実行ファイルのパスから、ini と lib ディレクトリを決める
 */

#include "main-win/main-win-module-path.h"

/*!
 * @brief 実行ファイルのパスを覚える
 * @param file_path GetModuleFileNameA が返したパス。末尾のヌルは含めない
 */
ModulePath::ModulePath(std::string_view file_path)
    : module_file(file_path)
{
}

/*!
 * @brief ini ファイルのパスを返す
 * @return 末尾 4 文字を .INI に替えたパス。4 文字未満のときは、そのパスを返す
 * @details 拡張子を探さない。Hengband.exe は Hengband.INI になる。
 */
std::string ModulePath::ini_file() const
{
    if (this->module_file.size() < 4) {
        return this->module_file;
    }

    std::string ini = this->module_file;
    ini.replace(ini.size() - 4, 4, ".INI");
    return ini;
}

/*!
 * @brief lib ディレクトリのパスを返す
 * @return 最後の \\ の次から lib\\ を置いたパス。パスが空なら空文字
 * @details 走査は添字 0 を見ない。区切りが無いか、先頭だけが \\ のときは、最初の 1 文字を残して lib\\ にする。
 */
std::string ModulePath::lib_directory() const
{
    if (this->module_file.empty()) {
        return {};
    }

    std::string directory = this->module_file;
    auto index = directory.size();
    for (; index > 0; --index) {
        if (directory[index] == '\\') {
            break;
        }
    }

    directory.replace(index + 1, std::string::npos, "lib\\");
    return directory;
}
