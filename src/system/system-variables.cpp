/*!
 * @brief グローバル変数の残骸
 * @todo 呼び出し関係を良く読んで消す方針で進めたい.
 */

#include "system/system-variables.h"
#include "locale/language-switcher.h"

/*!
 * @todo どこからも呼ばれていない。main関数辺りに移設するか、そもそもコメントでいいと思われる
 * コピーライト情報 / Link a copyright message into the executable
 */
/*
const concptr copyright[5] =
{
        "Copyright (c) 1989 James E. Wilson, Robert A. Keoneke",
        "",
        "This software may be copied and distributed for educational, research,",
        "and not for profit purposes provided that this copyright and statement",
        "are included in all such copies."
};
*/

std::string_view ANGBAND_SYS = "xxx";
std::string_view ANGBAND_KEYBOARD = _("JAPAN", "0");
std::string_view ANGBAND_GRAF = "ascii";
init_flags_type init_flags; //!< @todo このグローバル変数何とかしたい
