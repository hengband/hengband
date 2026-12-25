#include "cmd-io/cmd-gameoption.h"
#include "autopick/autopick.h"
#include "cmd-io/cmd-autopick.h"
#include "cmd-io/cmd-dump.h"
#include "core/asking-player.h"
#include "core/show-file.h"
#include "core/window-redrawer.h"
#include "floor/geometry.h"
#include "game-option/game-option-page.h"
#include "game-option/game-play-options.h"
#include "game-option/keymap-directory-getter.h"
#include "game-option/option-flags.h"
#include "game-option/option-types-table.h"
#include "game-option/special-options.h"
#include "io/input-context.h"
#include "io/input-key-acceptor.h"
#include "io/write-diary.h"
#include "main/sound-of-music.h"
#include "system/deferred-update-requests.h"
#include "system/inner-game-data.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "util/bit-flags-calculator.h"
#include "util/int-char-converter.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "view/display-symbol.h"
#include "world/world.h"
#include <fmt/format.h>
#include <ranges>
#include <string>

namespace {
struct opts {
    char key;
    std::string name;
    int row;
};

const std::vector<opts> option_fields = {
    { '1', _("    キー入力     オプション", "Input Options"), 3 },
    { '2', _("   マップ画面    オプション", "Map Screen Options"), 4 },
    { '3', _("  テキスト表示   オプション", "Text Display Options"), 5 },
    { '4', _("  ゲームプレイ   オプション", "Game-Play Options"), 6 },
    { '5', _("  行動中止関係   オプション", "Disturbance Options"), 7 },
    { '6', _("  簡易自動破壊   オプション", "Easy Auto-Destroyer Options"), 8 },
    { 'r', _("   プレイ記録    オプション", "Play record Options"), 9 },

    { 'p', _("自動拾いエディタ", "Auto-picker/destroyer editor"), 11 },
    { 'd', _(" 基本ウェイト量 ", "Base Delay Factor"), 12 },
    { 'h', _("低ヒットポイント", "Hitpoint Warning"), 13 },
    { 'm', _("  低魔力色閾値  ", "Mana Color Threshold"), 14 },
    { 'a', _("   自動セーブ    オプション", "Autosave Options"), 15 },
    { 'w', _("ウインドウフラグ", "Window Flags"), 16 },

    { 'b', _("      初期       オプション (参照のみ)", "Birth Options (Browse Only)"), 18 },
    { 'c', _("      詐欺       オプション", "Cheat Options"), 19 },
};
}

/*!
 * @brief セーブ頻度ターンの次の値を返す
 * @param current 現在のセーブ頻度ターン値
 * @return 次のセーブ頻度ターン値
 */
static int16_t toggle_frequency(int16_t current)
{
    switch (current) {
    case 0:
        return 50;
    case 50:
        return 100;
    case 100:
        return 250;
    case 250:
        return 500;
    case 500:
        return 1000;
    case 1000:
        return 2500;
    case 2500:
        return 5000;
    case 5000:
        return 10000;
    case 10000:
        return 25000;
    default:
        return 0;
    }
}

/*!
 * @brief 自動セーブオプションを変更するコマンドのメインルーチン
 * @param info 表示メッセージ
 */
static void do_cmd_options_autosave(PlayerType *player_ptr, std::string_view info)
{
    auto k = 0;
    constexpr auto n = 2;
    const auto header = fmt::format(_("{} ( リターンで次へ, y/n でセット, F で頻度を入力, ESC で決定 ) ", "{} (RET to advance, y/n to set, 'F' for frequency, ESC to accept) "), info);
    term_clear();
    while (true) {
        prt(header, 0, 0);
        for (auto i = 0; i < n; i++) {
            byte a = TERM_WHITE;
            if (i == k) {
                a = TERM_L_BLUE;
            }

            const auto &autosave = autosave_info[i];
            c_prt(a, fmt::format("{:<48}: {} ({})", autosave.description, (*autosave.value ? _("はい  ", "yes") : _("いいえ", "no ")), autosave.text), i + 2, 0);
        }

        prt(fmt::format(_("自動セーブの頻度： {} ターン毎", "Timed autosave frequency: every {} turns"), autosave_freq), 5, 0);
        move_cursor(k + 2, 50);
        auto ch = input_key_with_context(InputKind::OPTION, header);
        auto &autosave = autosave_info[k];
        switch (ch) {
        case ESCAPE:
            return;
        case '-':
        case '8':
            k = (n + k - 1) % n;
            break;
        case ' ':
        case '\n':
        case '\r':
        case '2':
            k = (k + 1) % n;
            break;
        case 'y':
        case 'Y':
        case '6':
            *autosave.value = true;
            k = (k + 1) % n;
            break;
        case 'n':
        case 'N':
        case '4':
            *autosave.value = false;
            k = (k + 1) % n;
            break;
        case 'f':
        case 'F':
            autosave_freq = toggle_frequency(autosave_freq);
            prt(fmt::format(_("自動セーブの頻度： {} ターン毎", "Timed autosave frequency: every {} turns"), autosave_freq), 5, 0);
            break;
        case '?':
            FileDisplayer(player_ptr->name).display(true, _("joption.txt#Autosave", "option.txt#Autosave"), 0, 0);
            term_clear();
            break;
        default:
            bell();
            break;
        }
    }
}

/*!
 * @brief 指定のサブウィンドウが指定のウィンドウフラグを持つか調べる
 * @param x ウィンドウ番号
 * @param y ウィンドウフラグ番号
 * @return 持つならTRUE、持たないかメインウィンドウならFALSE
 */
static bool has_window_flag(int x, int y)
{
    if (x == 0) {
        return false;
    }

    auto flag = i2enum<SubWindowRedrawingFlag>(y);
    return g_window_flags[x].has(flag);
}

/*!
 * @brief 指定のサブウィンドウに指定のウィンドウフラグをセットする
 * @param x ウィンドウ番号
 * @param y ウィンドウフラグ番号
 * @details
 * 未使用フラグはセットしない。
 */
static void set_window_flag(int x, int y)
{
    if (x == 0) {
        return;
    }

    auto flag = i2enum<SubWindowRedrawingFlag>(y);
    g_window_flags[x].set(flag);
}

/*!
 * @brief 指定のウィンドウフラグをサブウィンドウからクリアする
 * @param y ウィンドウフラグ番号
 */
static void clear_window_flag(int x, int y)
{
    g_window_flags[x].clear();
    if (x == 0) {
        return;
    }

    auto flag = i2enum<SubWindowRedrawingFlag>(y);
    for (auto &window_flag : g_window_flags) {
        window_flag.reset(flag);
    }
}

/*!
 * @brief ウィンドウオプションを変更するコマンドのメインルーチン /
 * Modify the "window" options
 */
static void do_cmd_options_win(PlayerType *player_ptr)
{
    int i, j;
    TERM_LEN y = 0;
    TERM_LEN x = 0;
    char ch;
    bool go = true;
    const auto old_flags = g_window_flags;
    constexpr auto header = _("ウィンドウ・フラグ (<方向>で移動, 't'でON/OFF,'s'でON(他窓OFF), ESC)", "Window Flags (<dir>, <t>oggle, <s>et, ESC) ");
    term_clear();
    while (go) {
        prt(header, 0, 0);
        for (j = 0; j < 8; j++) {
            byte a = TERM_WHITE;
            auto s = angband_term_name[j];
            if (j == x) {
                a = TERM_L_BLUE;
            }

            term_putstr(35 + j * 5 - strlen(s) / 2, 2 + j % 2, -1, a, s);
        }

        for (i = 0; i < 16; i++) {
            byte a = TERM_WHITE;
            concptr str = window_flag_desc[i];
            if (i == y) {
                a = TERM_L_BLUE;
            }

            if (!str) {
                str = _("(未使用)", "(Unused option)");
            }

            term_putstr(0, i + 5, -1, a, str);
            for (j = 0; j < 8; j++) {
                char c = '.';
                a = TERM_WHITE;
                if ((i == y) && (j == x)) {
                    a = TERM_L_BLUE;
                }

                if (g_window_flags[j].has(i2enum<SubWindowRedrawingFlag>(i))) {
                    c = 'X';
                }

                term_putch(35 + j * 5, i + 5, { a, c });
            }
        }

        bool has_flag = false;
        term_gotoxy(35 + x * 5, y + 5);
        ch = input_key_with_context(InputKind::OPTION, header);
        switch (ch) {
        case ESCAPE:
            go = false;
            break;
        case ' ':
        case 't':
        case 'T':
            has_flag = has_window_flag(x, y);
            g_window_flags[x].clear();
            if (x > 0 && !has_flag) {
                set_window_flag(x, y);
            }
            break;
        case 's':
        case 'S':
            if (x == 0) {
                break;
            }
            g_window_flags[x].clear();
            clear_window_flag(x, y);
            set_window_flag(x, y);
            break;
        case '?':
            FileDisplayer(player_ptr->name).display(true, _("joption.txt#Window", "option.txt#Window"), 0, 0);
            term_clear();
            break;
        default: {
            const auto dir = get_keymap_dir(ch);
            if (!dir) {
                bell();
                break;
            }
            const auto vec = dir.vec();
            x = (x + vec.x + 8) % 8;
            y = (y + vec.y + 16) % 16;
            break;
        }
        }
    }

    for (const auto &[term_index, term] : std::views::zip(std::views::iota(0), angband_terms)) {
        term_type *old = game_term;
        if (term == nullptr) {
            continue;
        }

        const auto flag_index = static_cast<size_t>(term_index);
        if (g_window_flags[flag_index] == old_flags[flag_index]) {
            continue;
        }

        term_activate(term);
        term_clear();
        term_fresh();
        term_activate(old);
    }
}

/*!
 * @brief チートオプションを変更するコマンドのメインルーチン
 * Interact with some options for cheating
 * @param info 表示メッセージ
 */
static void do_cmd_options_cheat(const FloorType &floor, std::string_view player_name, std::string_view info)
{
    term_clear();
    auto k = 0U;
    const auto n = cheat_info.size();
    const auto header = fmt::format(_("{} ( リターンで次へ, y/n でセット, ESC で決定 )", "{} (RET to advance, y/n to set, ESC to accept) "), info);
    while (true) {
        prt(header, 0, 0);

#ifdef JP
        /* 詐欺オプションをうっかりいじってしまう人がいるようなので注意 */
        prt("                                 <<  注意  >>", 11, 0);
        prt("      詐欺オプションを一度でも設定すると、スコア記録が残らなくなります！", 12, 0);
        prt("      後に解除してもダメですので、勝利者を目指す方はここのオプションはい", 13, 0);
        prt("      じらないようにして下さい。", 14, 0);
#endif
        for (auto i = 0U; i < n; i++) {
            auto a = TERM_WHITE;
            if (i == k) {
                a = TERM_L_BLUE;
            }

            const auto &cheat = cheat_info[i];
            const auto yesno = *cheat.value ? _("はい  ", "yes") : _("いいえ", "no ");
            c_prt(enum2i(a), fmt::format("{:<48}: {} ({})", cheat.description, yesno, cheat.text), i + 2, 0);
        }

        move_cursor(k + 2, 50);
        auto ch = input_key_with_context(InputKind::OPTION, header);
        if (const auto dir = get_keymap_dir(ch); dir.is_axial()) {
            ch = I2D(dir.dir());
        }

        const auto &cheat = cheat_info[k];
        switch (ch) {
        case ESCAPE:
            return;
        case '-':
        case '8':
            k = (n + k - 1) % n;
            break;
        case ' ':
        case '\n':
        case '\r':
        case '2':
            k = (k + 1) % n;
            break;
        case 'y':
        case 'Y':
        case '6': {
            auto &igd = InnerGameData::get_instance();
            if (!igd.is_no_score()) {
                exe_write_diary(floor, DiaryKind::DESCRIPTION, 0,
                    _("詐欺オプションをONにして、スコアを残せなくなった。", "gave up sending score to use cheating options."));
            }

            igd.add_no_score(cheat.flag_position * 256 + cheat.offset);
            *cheat.value = true;
            k = (k + 1) % n;
            break;
        }
        case 'n':
        case 'N':
        case '4':
            *cheat.value = false;
            k = (k + 1) % n;
            break;
        case '?':
            FileDisplayer(player_name).display(true, std::string(_("joption.txt#", "option.txt#")).append(cheat.text), 0, 0);
            term_clear();
            break;
        default:
            bell();
            break;
        }
    }
}

/*!
 * @brief ビットセットからゲームオプションを展開する / Extract option variables from bit sets
 */
void extract_option_vars(void)
{
    for (auto &option : option_info) {
        int os = option.flag_position;
        int ob = option.offset;
        if (g_option_flags[os] & (1UL << ob)) {
            *option.value = true;
        } else {
            *option.value = false;
        }
    }
}

/*!
 * @brief 標準オプションを変更するコマンドのメインルーチン /
 * Set or unset various options.
 * @details
 * <pre>
 * The user must use the "Ctrl-R" command to "adapt" to changes
 * in any options which control "visual" aspects of the game.
 * </pre>
 */
void do_cmd_options(PlayerType *player_ptr)
{
    TermCenteredOffsetSetter tcos(MAIN_TERM_MIN_COLS, MAIN_TERM_MIN_ROWS);

    char k;
    int skey;
    TERM_LEN i, y = 0;
    screen_save();
    const auto &igd = InnerGameData::get_instance();
    const auto &world = AngbandWorld::get_instance();
    while (true) {
        auto n = std::ssize(option_fields);
        if (!igd.is_no_score() && !allow_debug_opts) {
            n--;
        }

        term_clear();
        prt(_("[ オプションの設定 ]", "Game options"), 1, 0);
        while (true) {
            for (i = 0; i < n; i++) {
                byte a = TERM_WHITE;
                if (i == y) {
                    a = TERM_L_BLUE;
                }
                term_putstr(5, option_fields[i].row, -1, a, fmt::format("({:c}) {}", toupper(option_fields[i].key), option_fields[i].name));
            }

            constexpr auto prompt = _("<方向>で移動, Enterで決定, ESCでキャンセル, ?でヘルプ: ", "Move to <dir>, Select to Enter, Cancel to ESC, ? to help: ");
            prt(prompt, 21, 0);
            skey = input_special_key_with_context(InputKind::COMMAND_CHAR, prompt);
            if (!(skey & SKEY_MASK)) {
                k = (char)skey;
            } else {
                k = 0;
            }

            if (k == ESCAPE) {
                break;
            }

            if (angband_strchr("\n\r ", k)) {
                k = option_fields[y].key;
                break;
            }

            for (i = 0; i < n; i++) {
                if (tolower(k) == option_fields[i].key) {
                    break;
                }
            }

            if (i < n) {
                break;
            }

            if (k == '?') {
                break;
            }

            auto d = Direction::none();
            if (skey == SKEY_UP) {
                d = Direction(8);
            }
            if (skey == SKEY_DOWN) {
                d = Direction(2);
            }
            y = (y + d.vec().y + n) % n;
            if (d.vec().y == 0) {
                bell();
            }
        }

        if (k == ESCAPE) {
            break;
        }

        switch (k) {
        case '1': {
            do_cmd_options_aux(player_ptr, GameOptionPage::INPUT, _("キー入力オプション", "Input Options"));
            break;
        }
        case '2': {
            do_cmd_options_aux(player_ptr, GameOptionPage::MAPSCREEN, _("マップ画面オプション", "Map Screen Options"));
            break;
        }
        case '3': {
            do_cmd_options_aux(player_ptr, GameOptionPage::TEXT, _("テキスト表示オプション", "Text Display Options"));
            break;
        }
        case '4': {
            do_cmd_options_aux(player_ptr, GameOptionPage::GAMEPLAY, _("ゲームプレイ・オプション", "Game-Play Options"));
            break;
        }
        case '5': {
            do_cmd_options_aux(player_ptr, GameOptionPage::DISTURBANCE, _("行動中止関係のオプション", "Disturbance Options"));
            break;
        }
        case '6': {
            do_cmd_options_aux(player_ptr, GameOptionPage::AUTODESTROY, _("簡易自動破壊オプション", "Easy Auto-Destroyer Options"));
            break;
        }
        case 'R':
        case 'r': {
            do_cmd_options_aux(player_ptr, GameOptionPage::PLAYRECORD, _("プレイ記録オプション", "Play-record Options"));
            break;
        }
        case 'B':
        case 'b': {
            do_cmd_options_aux(player_ptr, GameOptionPage::BIRTH,
                (!world.wizard || !allow_debug_opts) ? _("初期オプション(参照のみ)", "Birth Options(browse only)")
                                                     : _("初期オプション((*)はスコアに影響)", "Birth Options ((*)) affect score"));
            break;
        }
        case 'C':
        case 'c': {
            if (!igd.is_no_score() && !allow_debug_opts) {
                bell();
                break;
            }

            do_cmd_options_cheat(*player_ptr->current_floor_ptr, player_ptr->name, _("詐欺師は決して勝利できない！", "Cheaters never win"));
            break;
        }
        case 'a':
        case 'A': {
            do_cmd_options_autosave(player_ptr, _("自動セーブ", "Autosave"));
            break;
        }
        case 'W':
        case 'w': {
            do_cmd_options_win(player_ptr);
            DeferredUpdateRequests::get_instance().fill_up_sub_flags();
            break;
        }
        case 'P':
        case 'p': {
            do_cmd_edit_autopick(player_ptr);
            break;
        }
        case 'D':
        case 'd': {
            clear_from(18);
            prt(fmt::format(_("現在ウェイト量(msec): {}", "Current Delay Factor(msec): {}"), delay_factor), 19, 0);
            constexpr auto prompt = _("コマンド: ウェイト量(msec)", "Command: Delay Factor(msec)");
            const auto new_delay_factor = input_integer(prompt, 0, 1000, delay_factor);
            if (new_delay_factor) {
                delay_factor = *new_delay_factor;
            }

            clear_from(18);
            break;
        }
        case 'H':
        case 'h': {
            clear_from(18);
            prt(_("コマンド: 低ヒットポイント警告", "Command: Hitpoint Warning"), 19, 0);
            while (true) {
                prt(fmt::format(_("現在の低ヒットポイント警告: {}0%", "Current hitpoint warning: {}0%"), hitpoint_warn), 22, 0);
                constexpr auto prompt = _("低ヒットポイント警告 (0-9) ESCで決定: ", "Hitpoint Warning (0-9 or ESC to accept): ");
                prt(prompt, 20, 0);
                k = input_key_with_context(InputKind::COMMAND_CHAR, prompt);
                if (k == ESCAPE) {
                    break;
                } else if (k == '?') {
                    FileDisplayer(player_ptr->name).display(true, _("joption.txt#Hitpoint", "option.txt#Hitpoint"), 0, 0);
                    term_clear();
                } else if (isdigit(k)) {
                    hitpoint_warn = D2I(k);
                } else {
                    bell();
                }
            }

            break;
        }
        case 'M':
        case 'm': {
            clear_from(18);
            prt(_("コマンド: 低魔力色閾値", "Command: Mana Color Threshold"), 19, 0);
            while (true) {
                prt(fmt::format(_("現在の低魔力色閾値: {}0%", "Current mana color threshold: {}0%"), mana_warn), 22, 0);
                constexpr auto prompt = _("低魔力閾値 (0-9) ESCで決定: ", "Mana color Threshold (0-9 or ESC to accept): ");
                prt(prompt, 20, 0);
                k = input_key_with_context(InputKind::COMMAND_CHAR, prompt);
                if (k == ESCAPE) {
                    break;
                } else if (k == '?') {
                    FileDisplayer(player_ptr->name).display(true, _("joption.txt#Manapoint", "option.txt#Manapoint"), 0, 0);
                    term_clear();
                } else if (isdigit(k)) {
                    mana_warn = D2I(k);
                } else {
                    bell();
                }
            }

            break;
        }
        case '?':
            FileDisplayer(player_ptr->name).display(true, _("joption.txt", "option.txt"), 0, 0);
            term_clear();
            break;
        default: {
            bell();
            break;
        }
        }

        msg_erase();
    }

    screen_load();
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::EQUIPPY);
}

/*!
 * @brief 標準オプションを変更するコマンドのサブルーチン
 * @param page オプションページ番号
 * @param info 表示メッセージ
 */
void do_cmd_options_aux(PlayerType *player_ptr, GameOptionPage page, std::string_view info)
{
    char ch;
    int k = 0, n = 0, l;
    int opt[MAIN_TERM_MIN_ROWS]{};
    const auto &world = AngbandWorld::get_instance();
    const auto browse_only = (page == GameOptionPage::BIRTH) && world.character_generated && (!world.wizard || !allow_debug_opts);
    for (auto i = 0; i < MAIN_TERM_MIN_ROWS; i++) {
        opt[i] = 0;
    }

    auto option_num = 0;
    for (auto &option : option_info) {
        if (option.page == page) {
            opt[n++] = option_num;
        }

        option_num++;
    }

    constexpr auto command = _("{} (リターン:次, {}ESC:終了, ?:ヘルプ) ", "{} (RET:next, {}, ?:help) ");
    const auto header = fmt::format(command, info, browse_only ? _("", "ESC:exit") : _("y/n:変更, ", "y/n:change, ESC:accept"));
    term_clear();
    while (true) {
        prt(header, 0, 0);
        if (page == GameOptionPage::AUTODESTROY) {
            constexpr auto mes = _("以下のオプションは、簡易自動破壊を使用するときのみ有効", "Following options will protect items from easy auto-destroyer.");
            c_prt(TERM_YELLOW, mes, 6, _(6, 3));
        }

        for (auto i = 0; i < n; i++) {
            byte a = TERM_WHITE;
            if (i == k) {
                a = TERM_L_BLUE;
            }

            const auto &option = option_info[opt[i]];
            const auto reply = *option.value ? _("はい  ", "yes") : _("いいえ", "no ");
            const auto label = fmt::format("{:<48}: {} ({})", option.description, reply, str_substr(option.text, 0, 19));
            if ((page == GameOptionPage::AUTODESTROY) && i > 2) {
                c_prt(a, label, i + 5, 0);
            } else {
                c_prt(a, label, i + 2, 0);
            }
        }

        if ((page == GameOptionPage::AUTODESTROY) && (k > 2)) {
            l = 3;
        } else {
            l = 0;
        }

        move_cursor(k + 2 + l, 50);
        ch = input_key_with_context(InputKind::OPTION, header);
        if (const auto dir = get_keymap_dir(ch); dir.is_axial()) {
            ch = I2D(dir.dir());
        }

        const auto &option = option_info[opt[k]];
        switch (ch) {
        case ESCAPE:
            return;
        case '-':
        case '8':
            k = (n + k - 1) % n;
            break;
        case ' ':
        case '\n':
        case '\r':
        case '2':
            k = (k + 1) % n;
            break;
        case 'y':
        case 'Y':
        case '6':
            if (browse_only) {
                break;
            }

            *option.value = true;
            k = (k + 1) % n;
            break;
        case 'n':
        case 'N':
        case '4':
            if (browse_only) {
                break;
            }

            *option.value = false;
            k = (k + 1) % n;
            break;
        case 't':
        case 'T':
            if (!browse_only) {
                *option.value = !*option.value;
            }

            break;
        case '?':
            FileDisplayer(player_ptr->name).display(true, std::string(_("joption.txt#", "option.txt#")).append(option.text), 0, 0);
            term_clear();
            break;
        default:
            bell();
            break;
        }
    }
}
