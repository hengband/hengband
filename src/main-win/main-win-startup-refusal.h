#pragma once
/*!
 * @file main-win-startup-refusal.h
 * @brief コードページと多重起動で起動を止める
 * @details windows.h はここには置かない。GetACP、ダイアログ、quit は .cpp に置く。
 */

#include <tl/optional.hpp>

//! UTF-8 でない日本語版と、すでに起動しているプロセスを止める
class StartupRefusal {
public:
    static tl::optional<int> refuse_unsupported_code_page();
    static tl::optional<int> refuse_second_instance();
};
