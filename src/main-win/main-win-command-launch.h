#pragma once
/*!
 * @file main-win-command-launch.h
 * @brief コマンドラインを解釈し、ヘッドレスならゲームを始める
 * @details windows.h はここには置かない。引数の解釈とヘッドレス起動は .cpp に置く。
 */

#include <tl/optional.hpp>

//! 多重起動の確認より後にコマンドラインを解釈する
class CommandLaunch {
public:
    static tl::optional<int> start();
};
