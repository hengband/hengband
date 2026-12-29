#include "status/shape-changer.h"
#include "autopick/autopick-reader-writer.h"
#include "avatar/avatar.h"
#include "birth/birth-body-spec.h"
#include "birth/birth-stat.h"
#include "core/disturbance.h"
#include "core/stuff-handler.h"
#include "grid/grid.h"
#include "hpmp/hp-mp-processor.h"
#include "locale/english.h"
#include "mutation/mutation-investor-remover.h"
#include "player-base/player-class.h"
#include "player-base/player-race.h"
#include "player-info/class-info.h"
#include "player/player-damage.h"
#include "player/player-personality.h"
#include "player/player-sex.h"
#include "player/player-status.h"
#include "player/race-info-table.h"
#include "spell/spells-status.h"
#include "status/bad-status-setter.h"
#include "status/base-status.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"
#include "util/enum-converter.h"
#include "view/display-messages.h"
#include <fmt/format.h>

void do_poly_wounds(PlayerType *player_ptr)
{
    int16_t hit_p = (player_ptr->mhp - player_ptr->chp);
    auto change = static_cast<TIME_EFFECT>(Dice::roll(PlayerLevel::get_instance().current(), 5));
    auto nasty_effect = one_in_(5);
    const auto &player_cut = player_ptr->effects()->cut();
    if (!player_cut.is_active() && (hit_p == 0) && !nasty_effect) {
        return;
    }

    msg_print(_("傷がより軽いものに変化した。", "Your wounds are polymorphed into less serious ones."));
    hp_player(player_ptr, change);
    BadStatusSetter bss(player_ptr);
    if (!nasty_effect) {
        (void)bss.mod_cut(change / 2);
        return;
    }

    msg_print(_("新たな傷ができた！", "A new wound was created!"));
    take_hit(player_ptr, DAMAGE_LOSELIFE, change / 2, _("変化した傷", "a polymorphed wound"));
    (void)bss.set_cut(change);
}

/*
 * Change player race
 */
void change_race(PlayerType *player_ptr, PlayerRaceType new_race, concptr effect_msg)
{
    auto title = race_info[enum2i(new_race)].title.data();
    PlayerRaceType old_race = player_ptr->prace;
#ifdef JP
    msg_print("あなたは{}{}に変化した！", effect_msg, title);
#else
    msg_print("You turn into {} {}{}!", (is_a_vowel((effect_msg[0]) ? effect_msg[0] : title[0]) ? "an" : "a"), effect_msg, title);
#endif

    chg_virtue(player_ptr, Virtue::CHANCE, 2);
    if (enum2i(player_ptr->prace) < 32) {
        player_ptr->old_race1 |= 1UL << enum2i(player_ptr->prace);
    } else {
        player_ptr->old_race2 |= 1UL << (enum2i(player_ptr->prace) - 32);
    }

    player_ptr->prace = new_race;
    rp_ptr = &race_info[enum2i(player_ptr->prace)];
    player_ptr->expfact = rp_ptr->r_exp + cp_ptr->c_exp;

    PlayerClass pc(player_ptr);
    bool is_special_class = pc.equals(PlayerClassType::MONK);
    is_special_class |= pc.equals(PlayerClassType::FORCETRAINER);
    is_special_class |= pc.equals(PlayerClassType::NINJA);
    PlayerRace pr(player_ptr);
    bool is_special_race = pr.equals(PlayerRaceType::KLACKON);
    is_special_race |= pr.equals(PlayerRaceType::SPRITE);
    if (is_special_class && is_special_race) {
        player_ptr->expfact -= 15;
    }

    get_height_weight(player_ptr);

    const auto r_mhp = pc.equals(PlayerClassType::SORCERER) ? rp_ptr->r_mhp / 2 : rp_ptr->r_mhp;
    player_ptr->hit_dice = Dice(1, r_mhp + cp_ptr->c_mhp + ap_ptr->a_mhp);

    roll_hitdice(player_ptr, SPOP_NONE);
    check_experience(player_ptr);
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(MainWindowRedrawingFlag::BASIC);
    dur.set_flag(StatusRecalculatingFlag::BONUS);
    handle_stuff(player_ptr);

    if (old_race != player_ptr->prace) {
        autopick_load_pref(player_ptr, false);
    }

    lite_spot(player_ptr, player_ptr->get_position());
}

void do_poly_self(PlayerType *player_ptr)
{
    int power = PlayerLevel::get_instance().current();

    msg_print(_("あなたは変化の訪れを感じた...", "You feel a change coming over you..."));
    chg_virtue(player_ptr, Virtue::CHANCE, 1);

    PlayerRace pr(player_ptr);
    if ((power > randint0(20)) && one_in_(3) && !pr.equals(PlayerRaceType::ANDROID)) {
        std::string effect_msg;
        std::string_view sex_msg;
        PlayerRaceType new_race;

        power -= 10;
        if ((power > randint0(5)) && one_in_(4)) {
            power -= 2;
            if (player_ptr->psex == SEX_MALE) {
                player_ptr->psex = SEX_FEMALE;
                sp_ptr = &sex_info[player_ptr->psex];
                sex_msg = _("女性の", "female");
            } else {
                player_ptr->psex = SEX_MALE;
                sp_ptr = &sex_info[player_ptr->psex];
                sex_msg = _("男性の", "male");
            }
        }

        if ((power > randint0(30)) && one_in_(5)) {
            int tmp = 0;
            power -= 15;
            while (tmp < A_MAX) {
                if (one_in_(2)) {
                    const auto amount = randint1(6) + 6;
                    const auto is_permanent = one_in_(3);
                    (void)dec_stat(player_ptr, tmp, amount, is_permanent);
                    power -= 1;
                }
                tmp++;
            }

            (void)dec_stat(player_ptr, A_CHR, randint1(6), true);

            effect_msg = _("奇形の", "deformed ");
            if (!sex_msg.empty()) {
                effect_msg.append(sex_msg).append(_("", " "));
            }
        }

        while ((power > randint0(20)) && one_in_(10)) {
            power -= 10;

            if (!lose_mutation(player_ptr, 0)) {
                msg_print(_("奇妙なくらい普通になった気がする。", "You feel oddly normal."));
            }
        }

        do {
            new_race = randnum0<PlayerRaceType>(MAX_RACES);
        } while (pr.equals(new_race) || (new_race == PlayerRaceType::ANDROID));

        change_race(player_ptr, new_race, effect_msg.data());
    }

    if ((power > randint0(30)) && one_in_(6)) {
        int tmp = 0;
        power -= 20;
        msg_print(_("{}の構成が変化した！", "Your internal organs are rearranged!"), pr.equals(PlayerRaceType::ANDROID) ? "機械" : "内臓");

        while (tmp < A_MAX) {
            const auto amount = randint1(6) + 6;
            const auto is_permanent = one_in_(3);
            (void)dec_stat(player_ptr, tmp, amount, is_permanent);
            tmp++;
        }
        if (one_in_(6)) {
            msg_print(_("現在の姿で生きていくのは困難なようだ！", "You find living difficult in your present form!"));
            const auto player_level = PlayerLevel::get_instance().current();
            take_hit(player_ptr, DAMAGE_LOSELIFE, Dice::roll(randint1(10), player_level), _("致命的な突然変異", "a lethal mutation"));

            power -= 10;
        }
    }

    if ((power > randint0(20)) && one_in_(4)) {
        power -= 10;

        get_max_stats(player_ptr);
        roll_hitdice(player_ptr, SPOP_NONE);
    }

    while ((power > randint0(15)) && one_in_(3)) {
        power -= 7;
        (void)gain_mutation(player_ptr, 0);
    }

    if (power > randint0(5)) {
        power -= 5;
        do_poly_wounds(player_ptr);
    }

    while (power > 0) {
        status_shuffle(player_ptr);
        power--;
    }
}
