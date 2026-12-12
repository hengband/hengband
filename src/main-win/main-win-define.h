#pragma once

#include <string_view>

// max. length of full pathname
constexpr auto MAIN_WIN_MAX_PATH = 1024;
inline constexpr std::wstring_view APPLICATION_NAME = L"ANGBAND"; //!< アプリケーション名。ウィンドウクラス名にも使う
