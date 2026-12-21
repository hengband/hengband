/*!
 * @file system-variables.cpp
 * @brief グローバル変数の残骸
 * @todo 呼び出し関係を良く読んで消す方針で進めたい.
 */

#include "system/system-variables.h"
#include "locale/language-switcher.h"

std::string_view ANGBAND_SYS = "xxx";
std::string_view ANGBAND_KEYBOARD = _("JAPAN", "0");
std::string_view ANGBAND_GRAF = "ascii";
init_flags_type init_flags; //!< @todo このグローバル変数何とかしたい
