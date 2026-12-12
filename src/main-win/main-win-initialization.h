#pragma once
/*!
 * @file main-win-initialization.h
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版固有実装(設定ファイルの読み書き)ヘッダ
 */

#include <filesystem>

void set_ini_path(const std::filesystem::path &file);
void load_prefs();
void save_prefs();
