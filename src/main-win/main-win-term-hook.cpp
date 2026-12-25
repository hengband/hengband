/*!
 * @file main-win-term-hook.cpp
 * @brief セル描画以外のターミナルフック
 */

#include "main-win/main-win-term-hook.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-terminal-operations.h"
#include "term/term-color-types.h"
#include "util/angband-files.h"

/*!
 * @brief Create and initialize a "term_data" given a title
 * @param td 登録するターミナル
 */
void term_data_link(term_data *td)
{
    term_type *t = &td->t;
    term_init(t, td->cols, td->rows, FILE_READ_BUFF_SIZE);
    t->soft_cursor = true;
    t->higher_pict = true;
    t->attr_blank = TERM_WHITE;
    t->char_blank = ' ';
    t->frontend = windows_terminal_operations();
    t->data = (vptr)(td);
}
