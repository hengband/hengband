/*!
 * @brief 剣術の実装 / Blade arts
 * @date 2014/01/17
 * @author
 * Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke\n
 * This software may be copied and distributed for educational, research,\n
 * and not for profit purposes provided that this copyright and statement\n
 * are included in all such copies.  Other copyrights may also apply.\n
 * 2014 Deskull rearranged comment for Doxygen.\n
 */

#include "action/action-limited.h"
#include "core/asking-player.h"
#include "core/window-redrawer.h"
#include "floor/floor-object.h"
#include "game-option/disturbance-options.h"
#include "game-option/text-display-options.h"
#include "inventory/inventory-slot-types.h"
#include "io/command-repeater.h"
#include "io/input-context.h"
#include "io/input-key-requester.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "object/item-use-flags.h"
#include "player-base/player-class.h"
#include "player-info/equipment-info.h"
#include "player-info/samurai-data-type.h"
#include "player-status/player-energy.h"
#include "player/player-realm.h"
#include "player/player-spell-status.h"
#include "spell/magic-type.h"
#include "spell/spells-execution.h"
#include "system/deferred-update-requests.h"
#include "system/item/item-entity.h"
#include "term/screen-processor.h"
#include "util/int-char-converter.h"
#include "util/menu-column-switcher.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include <fmt/format.h>
#include <iterator>
#include <vector>

/*!
 * @brief 必殺剣の一覧で選んだものから、技の ID を引く
 * @param selections 定義のある技の ID を、ID の小さい順に詰めた一覧
 * @param is_menu メニュー表示で選んだか
 * @param choice メニュー表示なら選んだ行の技の ID、そうでなければ一覧の記号の添字 (a が 0)
 * @return 技の ID。範囲外を選んだときは値なし
 * @details メニュー表示はカーソルが技の ID を指し、記号は定義のある技を詰めた一覧の添字を指す。
 * 定義に抜けた枠があると両者はずれるので、取り違えないようにここで引き分ける。
 */
tl::optional<int> hissatsu_spell_id_of_choice(std::span<const int> selections, bool is_menu, int choice)
{
    if (is_menu) {
        if ((choice < 0) || (choice >= 32)) {
            return tl::nullopt;
        }
        return choice;
    }

    if ((choice < 0) || (choice >= std::ssize(selections))) {
        return tl::nullopt;
    }
    return selections[choice];
}

/*!
 * @brief 使用可能な剣術を選択する /
 * Allow user to choose a blade arts.
 * @param sn 選択した特殊技能ID、キャンセルの場合-1、不正な選択の場合-2を返す
 * @return 発動可能な魔法を選択した場合TRUE、キャンセル処理か不正な選択が行われた場合FALSEを返す。
 * @details
 * If a valid spell is chosen, saves it in '*sn' and returns TRUE\n
 * If the user hits escape, returns FALSE, and set '*sn' to -1\n
 * If there are no legal choices, returns FALSE, and sets '*sn' to -2\n
 *\n
 * The "prompt" should be "cast", "recite", or "study"\n
 * The "known" should be TRUE for cast/pray, FALSE for study\n
 *\n
 * nb: This function has a (trivial) display bug which will be obvious\n
 * when you run it. It's probably easy to fix but I haven't tried,\n
 * sorry.\n
 */
static int get_hissatsu_power(PlayerType *player_ptr, SPELL_IDX *sn)
{
    int j = 0;
    POSITION y = 1;
    POSITION x = 15;
    PLAYER_LEVEL plev = player_ptr->lev;
    char choice;
    concptr p = _("必殺剣", "special attack");
    int menu_line = (use_menu ? 1 : 0);

    /* Assume cancelled */
    *sn = (-1);

    /* Get the spell, if available */
    if (const auto code = repeat_pull(); code) {
        *sn = *code;
        /* Verify the spell */
        if (0 <= *sn && *sn < 32 && PlayerRealm::get_spell_info(RealmType::HISSATSU, *sn).can_learn_at(plev)) {
            /* Success */
            return true;
        }
    }

    auto flag = false;
    auto redraw = false;

    int i;
    std::vector<int> selections;
    for (i = 0; i < 32; i++) {
        if (PlayerRealm::get_spell_info(RealmType::HISSATSU, i).is_learnable()) {
            selections.push_back(i);
        }
    }

    constexpr auto fmt = _("({} {:c}-{:c}, '*'で一覧, ESC) どの{}を使いますか？", "({}s {:c}-{:c}, *=List, ESC=exit) Use which {}? ");
    const auto first_label = I2A(0);
    const auto last_label = I2AD(static_cast<int>(std::ssize(selections)) - 1);
    const auto prompt = fmt::format(fmt, str_upcase_first(p), first_label, last_label, p);

    if (use_menu) {
        screen_save();
    }
    choice = always_show_list ? ESCAPE : 1;

    const auto realm_status = PlayerSpellStatus(player_ptr).realm1();
    while (!flag) {
        if (choice == ESCAPE) {
            choice = ' ';
        } else {
            const auto new_choice = input_spell_choice(prompt, { .first_label = first_label, .last_label = last_label, .list = redraw, .menu = use_menu });
            if (!new_choice) {
                break;
            }

            choice = *new_choice;
        }

        auto should_redraw_cursor = true;
        if (use_menu && choice != ' ') {
            switch (choice) {
            case '0': {
                screen_load();
                return false;
            }

            case '8':
            case 'k':
            case 'K': {
                do {
                    menu_line += 31;
                    if (menu_line > 32) {
                        menu_line -= 32;
                    }
                } while (!realm_status.is_learned(menu_line - 1));
                break;
            }

            case '2':
            case 'j':
            case 'J': {
                do {
                    menu_line++;
                    if (menu_line > 32) {
                        menu_line -= 32;
                    }
                } while (!realm_status.is_learned(menu_line - 1));
                break;
            }

            case '4':
            case 'h':
            case 'H':
            case '6':
            case 'l':
            case 'L': {
                const auto is_left_key = (choice == '4') || (choice == 'h') || (choice == 'H');
                menu_line = switch_menu_column(menu_line, is_left_key, 32, [&realm_status](int i) { return realm_status.is_learned(i); });
                break;
            }

            case 'x':
            case 'X':
            case '\r':
            case '\n': {
                i = menu_line - 1;
                should_redraw_cursor = false;
                break;
            }
            }
        }
        /* Request redraw */
        if ((choice == ' ') || (choice == '*') || (choice == '?') || (use_menu && should_redraw_cursor)) {
            /* Show the list */
            if (!redraw || use_menu) {
                int line;
                redraw = true;
                if (!use_menu) {
                    screen_save();
                }

                /* Display a list of spells */
                prt("", y, x);
                put_str(_("名前              Lv  MP      名前              Lv  MP ", "name              Lv  SP      name              Lv  SP "), y, x + 5);
                prt("", y + 1, x);
                /* Dump the spells */
                for (i = 0, line = 0; i < 32; i++) {
                    const auto &spell = PlayerRealm::get_spell_info(RealmType::HISSATSU, i);

                    if (!spell.is_learnable()) {
                        continue;
                    }
                    line++;

                    /* Access the spell */
                    if (!spell.can_learn_at(plev)) {
                        continue;
                    }
                    if (!realm_status.is_learned(i)) {
                        continue;
                    }
                    std::string psi_desc;
                    if (use_menu) {
                        if (i == (menu_line - 1)) {
                            psi_desc = _("  》", "  > ");
                        } else {
                            psi_desc = "    ";
                        }

                    } else {
                        psi_desc = fmt::format("  {:c})", I2AD(line - 1));
                    }

                    /* Dump the spell --(-- */
                    const auto &spell_name = PlayerRealm::get_spell_name(RealmType::HISSATSU, i);
                    psi_desc.append(fmt::format(" {:<18}{:2} {:3}", spell_name, spell.get_learn_level(), spell.smana));
                    prt(psi_desc, y + (line % 17) + (line >= 17), x + (line / 17) * 30);
                    prt("", y + (line % 17) + (line >= 17) + 1, x + (line / 17) * 30);
                }
            }

            /* Hide the list */
            else {
                /* Hide list */
                redraw = false;
                screen_load();
            }

            /* Redo asking */
            continue;
        }

        if (!use_menu) {
            const auto index = AD2I(choice);
            if (!index) {
                bell();
                continue;
            }

            i = *index;
        }

        // 習得済みで、今のレベルで使える技だけを選べる
        const auto spell_id = hissatsu_spell_id_of_choice(selections, use_menu, i);
        if (!spell_id || !realm_status.is_learned(*spell_id) || !PlayerRealm::get_spell_info(RealmType::HISSATSU, *spell_id).can_learn_at(plev)) {
            bell();
            continue;
        }

        j = *spell_id;

        /* Stop the loop */
        flag = true;
    }
    if (redraw) {
        screen_load();
    }

    DeferredUpdateRequests::get_instance().set_flag(SubWindowRedrawingFlag::SPELL);
    window_stuff(player_ptr);

    /* Abort if needed */
    if (!flag) {
        return false;
    }

    /* Save the choice */
    (*sn) = j;

    repeat_push((COMMAND_CODE)j);

    /* Success */
    return true;
}

/*!
 * @brief 剣術コマンドのメインルーチン
 */
void do_cmd_hissatsu(PlayerType *player_ptr)
{
    SPELL_IDX n = 0;

    if (cmd_limit_confused(player_ptr)) {
        return;
    }
    if (!has_melee_weapon(player_ptr, INVEN_MAIN_HAND) && !has_melee_weapon(player_ptr, INVEN_SUB_HAND)) {
        if (flush_failure) {
            flush();
        }
        msg_print(_("武器を持たないと必殺技は使えない！", "You need to wield a weapon!"));
        return;
    }
    if (PlayerSpellStatus(player_ptr).realm1().is_nothing_learned()) {
        msg_print(_("何も技を知らない。", "You don't know any special attacks."));
        return;
    }

    PlayerClass(player_ptr).break_samurai_stance({ SamuraiStanceType::MUSOU, SamuraiStanceType::IAI, SamuraiStanceType::FUUJIN, SamuraiStanceType::KOUKIJIN });

    if (!get_hissatsu_power(player_ptr, &n)) {
        return;
    }

    const auto &spell = PlayerRealm::get_spell_info(RealmType::HISSATSU, n);

    /* Verify "dangerous" spells */
    if (spell.smana > player_ptr->csp) {
        if (flush_failure) {
            flush();
        }
        /* Warning */
        msg_print(_("ＭＰが足りません。", "You do not have enough mana to use this power."));
        msg_erase();
        return;
    }

    sound(SoundKind::ZAP);

    if (!exe_spell(player_ptr, RealmType::HISSATSU, n, SpellProcessType::CAST)) {
        return;
    }

    PlayerEnergy(player_ptr).set_player_turn_energy(100);
    player_ptr->csp -= spell.smana;
    if (player_ptr->csp < 0) {
        player_ptr->csp = 0;
    }

    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(MainWindowRedrawingFlag::MP);
}

/*!
 * @brief 剣術コマンドの学習
 */
void do_cmd_gain_hissatsu(PlayerType *player_ptr)
{
    PlayerClass(player_ptr).break_samurai_stance({ SamuraiStanceType::MUSOU, SamuraiStanceType::KOUKIJIN });
    if (cmd_limit_blind(player_ptr) || cmd_limit_confused(player_ptr)) {
        return;
    }

    if (!(player_ptr->new_spells)) {
        msg_print(_("新しい必殺技を覚えることはできない！", "You cannot learn any new special attacks!"));
        return;
    }

#ifdef JP
    msg_print("あと {} 種の必殺技を学べる。", player_ptr->new_spells);
#else
    msg_print("You can learn {} new special attack{}.", player_ptr->new_spells, (player_ptr->new_spells == 1 ? "" : "s"));
#endif

    constexpr auto q = _("どの書から学びますか? ", "Study which book? ");
    constexpr auto s = _("読める書がない。", "You have no books that you can read.");
    constexpr auto options = USE_INVEN | USE_FLOOR;
    const auto &[item, i_idx] = choose_item(player_ptr, q, s, options, TvalItemTester(ItemKindType::HISSATSU_BOOK));
    if (!item) {
        return;
    }

    const auto sval = *item->bi_key.sval();
    auto gain = false;
    auto realm_status = PlayerSpellStatus(player_ptr).realm1();
    for (auto i = sval * 8; i < sval * 8 + 8; i++) {
        if (realm_status.is_learned(i)) {
            continue;
        }

        if (!PlayerRealm::get_spell_info(RealmType::HISSATSU, i).can_learn_at(player_ptr->lev)) {
            continue;
        }

        realm_status.set_learned(i);
        realm_status.set_worked(i);
        const auto &spell_name = PlayerRealm::get_spell_name(RealmType::HISSATSU, i);
        msg_print(_("{}の技を覚えた。", "You have learned the special attack of {}."), spell_name);
        player_ptr->spell_order_learned.push_back(i);
        gain = true;
    }

    if (!gain) {
        msg_print(_("何も覚えられなかった。", "You were not able to learn any special attacks."));
    } else {
        PlayerEnergy(player_ptr).set_player_turn_energy(100);
    }

    DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::SPELLS);
}
