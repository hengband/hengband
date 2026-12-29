/*!
 * @file mind-power-getter.cpp
 * @brief 使う特殊能力を選ぶ処理
 */

#include "mind/mind-power-getter.h"
#include "bot/bot-json-output.h"
#include "core/asking-player.h"
#include "core/window-redrawer.h"
#include "game-option/text-display-options.h"
#include "inventory/inventory-slot-types.h"
#include "io/command-repeater.h"
#include "io/input-context.h"
#include "io/input-key-requester.h"
#include "main/sound-of-music.h"
#include "mind/mind-explanations-table.h"
#include "mind/mind-info.h"
#include "mind/mind-types.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "util/enum-converter.h"
#include "util/int-char-converter.h"
#include "util/string-processor.h"
#include <fmt/format.h>

MindPowerGetter::MindPowerGetter(PlayerType *player_ptr)
    : player_ptr(player_ptr)
    , use_mind(MindKindType::MINDCRAFTER)
    , menu_line(use_menu ? 1 : 0)
{
}

/*!
 * @brief 使用可能な特殊技能を選択する /
 * Allow user to choose a mindcrafter power.
 * @param sn 選択した特殊技能ID、キャンセルの場合-1、不正な選択の場合-2を返す
 * @param only_browse 一覧を見るだけの場合trueを返す
 * @return 発動可能な魔法を選択した場合true、キャンセル処理か不正な選択が行われた場合falseを返す。
 * @details
 * If a valid spell is chosen, saves it in '*sn' and returns true\n
 * If the user hits escape, returns false, and set '*sn' to -1\n
 * If there are no legal choices, returns false, and sets '*sn' to -2\n
 *\n
 * The "prompt" should be "cast", "recite", or "study"\n
 * The "known" should be true for cast/pray, false for study\n
 *\n
 * nb: This function has a (trivial) display bug which will be obvious\n
 * when you run it. It's probably easy to fix but I haven't tried,\n
 * sorry.\n
 */
bool MindPowerGetter::get_mind_power(SPELL_IDX *sn, bool only_browse)
{
    select_mind_description();
    if (select_spell_index(sn)) {
        return true;
    }

    for (this->index = 0; this->index < std::ssize(this->mind_ptr->info); this->index++) {
        if (mind_ptr->info[this->index].min_lev <= PlayerLevel::get_instance().current()) {
            this->num++;
        }
    }

    constexpr auto fmt_browse = _("({} {:c}-{:c}, '*'で一覧, ESC) どの{}について知りますか？", "({}s {:c}-{:c}, *=List, ESC=exit) Browse which {}? ");
    constexpr auto fmt_use = _("({} {:c}-{:c}, '*'で一覧, ESC) どの{}を使いますか？", "({}s {:c}-{:c}, *=List, ESC=exit) Use which {}? ");
    const auto desc_upcased = str_upcase_first(this->mind_description);
    const auto first_label = I2A(0);
    const auto last_label = I2A(this->num - 1);
    const auto prompt = only_browse ? fmt::format(fmt_browse, desc_upcased, first_label, last_label, this->mind_description) : fmt::format(fmt_use, desc_upcased, first_label, last_label, this->mind_description);

    if (use_menu && !only_browse) {
        screen_save();
    }

    this->choice = (always_show_list || use_menu) ? ESCAPE : 1;
    this->decide_mind_choice(prompt, first_label, last_label, only_browse);

    if (this->redraw && !only_browse) {
        screen_load();
    }

    DeferredUpdateRequests::get_instance().set_flag(SubWindowRedrawingFlag::SPELL);
    window_stuff(this->player_ptr);
    if (!this->flag) {
        return false;
    }

    *sn = this->index;
    repeat_push((COMMAND_CODE)this->index);
    return true;
}

/*!
 * @brief 職業ごとの特殊技能表記を取得する
 */
void MindPowerGetter::select_mind_description()
{
    switch (this->player_ptr->pclass)
    case PlayerClassType::MINDCRAFTER: {
        this->use_mind = MindKindType::MINDCRAFTER;
        this->mind_description = _("超能力", "mindcraft");
        break;
    case PlayerClassType::FORCETRAINER:
        this->use_mind = MindKindType::KI;
        this->mind_description = _("練気術", "Force");
        break;
    case PlayerClassType::BERSERKER:
        this->use_mind = MindKindType::BERSERKER;
        this->mind_description = _("技", "brutal power");
        break;
    case PlayerClassType::MIRROR_MASTER:
        this->use_mind = MindKindType::MIRROR_MASTER;
        this->mind_description = _("鏡魔法", "magic");
        break;
    case PlayerClassType::NINJA:
        this->use_mind = MindKindType::NINJUTSU;
        this->mind_description = _("忍術", "ninjutsu");
        break;
    case PlayerClassType::DANCER:
        this->use_mind = MindKindType::DANCER;
        this->mind_description = _("技", "technique");
        break;
    default:
        this->use_mind = MindKindType::MINDCRAFTER;
        this->mind_description = _("超能力", "mindcraft");
        break;
    }
}

bool MindPowerGetter::select_spell_index(SPELL_IDX *sn)
{
    this->mind_ptr = &mind_powers[enum2i(this->use_mind)];
    *sn = -1;
    auto code = repeat_pull();
    if (!code) {
        return false;
    }

    *sn = *code;
    if (*sn == INVEN_FORCE) {
        code = repeat_pull();
        if (code) {
            *sn = *code;
        }
    }

    return mind_ptr->info[*sn].min_lev <= PlayerLevel::get_instance().current();
}

bool MindPowerGetter::decide_mind_choice(std::string_view prompt, char first_label, char last_label, const bool only_browse)
{
    while (!this->flag) {
        if (this->choice == ESCAPE) {
            this->choice = ' ';
        } else {
            const auto command = input_spell_choice(prompt, { .first_label = first_label, .last_label = last_label, .list = this->redraw, .browse = only_browse, .menu = use_menu });
            if (!command) {
                break;
            }

            this->choice = *command;
        }

        if (!interpret_mind_key_input(only_browse)) {
            return false;
        }

        if (display_minds_chance(only_browse)) {
            continue;
        }

        make_choice_lower();
        if ((this->index < 0) || (this->index >= this->num)) {
            bell();
            continue;
        }

        this->spell = &mind_ptr->info[this->index];
        this->flag = true;
    }

    return true;
}

bool MindPowerGetter::interpret_mind_key_input(const bool only_browse)
{
    if (!use_menu || this->choice == ' ') {
        return true;
    }

    this->should_redraw_cursor = true;
    switch (this->choice) {
    case '0':
        if (!only_browse) {
            screen_load();
        }

        return false;
    case '8':
    case 'k':
    case 'K':
        this->menu_line += (this->num - 1);
        break;
    case '2':
    case 'j':
    case 'J':
        this->menu_line++;
        break;
    case 'x':
    case 'X':
    case '\r':
    case '\n':
        this->index = this->menu_line - 1;
        this->should_redraw_cursor = false;
        break;
    default:
        break;
    }

    if (this->menu_line > this->num) {
        this->menu_line -= this->num;
    }

    return true;
}

/*!
 * @brief 技の一覧と成功率を表示する
 * @param only_browse 調べるだけなら true
 * @return 一覧を表示したら true (一覧を出すキーが押されておらず、メニューの描き直しも要らなければ false)
 */
bool MindPowerGetter::display_minds_chance(const bool only_browse)
{
    if ((this->choice != ' ') && (this->choice != '*') && (this->choice != '?') && (!use_menu || !this->should_redraw_cursor)) {
        return false;
    }

    if (!this->redraw || use_menu) {
        this->redraw = true;
        if (!only_browse && !use_menu) {
            screen_save();
        }

        prt("", y, x);
        put_str(_("名前", "Name"), y, x + 5);
        put_str(fmt::format(_("Lv   {}   失率 効果", "Lv   {}   Fail Info"), MindCostLabel::get(this->use_mind)), y, x + 35);
        display_each_mind_chance(only_browse);
        prt("", y + this->index + 1, x);
        return true;
    }

    if (only_browse) {
        return true;
    }

    this->redraw = false;
    hide_bot_drawn_screen();

    screen_load();
    return true;
}

void MindPowerGetter::display_each_mind_chance(bool only_browse)
{
    std::vector<BotPowerListRow> bot_rows;
    for (this->index = 0; this->index < std::ssize(mind_ptr->info); this->index++) {
        this->spell = &mind_ptr->info[this->index];
        if (this->spell->min_lev > PlayerLevel::get_instance().current()) {
            break;
        }

        const auto [chance, mana_cost] = calc_mind_power_chance(this->player_ptr, this->use_mind, this->index);
        const auto comment = mindcraft_info(this->player_ptr, this->use_mind, this->index);
        std::string psi_desc;
        if (use_menu) {
            if (this->index == (this->menu_line - 1)) {
                psi_desc = _("  》 ", "  >  ");
            } else {
                psi_desc = "     ";
            }
        } else {
            psi_desc = fmt::format("  {:c}) ", I2A(this->index));
        }

        psi_desc.append(fmt::format("{:<30}{:2} {:4}{} {:3}%{}", this->spell->name, this->spell->min_lev, mana_cost, (((this->use_mind == MindKindType::MINDCRAFTER) && (this->index == 13)) ? _("～", "~ ") : "  "), chance, comment));
        prt(psi_desc, y + this->index + 1, x);
        bot_rows.push_back({ I2A(this->index), 0, this->spell->name, this->spell->min_lev, mana_cost, chance, comment });
    }

    output_bot_json_power_list_snapshot(this->player_ptr, "mind", bot_rows, 0, only_browse);
}

void MindPowerGetter::make_choice_lower()
{
    if (use_menu) {
        return;
    }

    this->index = A2I(this->choice);
}
