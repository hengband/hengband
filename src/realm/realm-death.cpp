/*!
 * @file realm-death.cpp
 * @brief 暗黒領域魔法の実装
 */

#include "realm/realm-death.h"
#include "avatar/avatar.h"
#include "cmd-action/cmd-spell.h"
#include "hpmp/hp-mp-processor.h"
#include "player-base/player-class.h"
#include "player-info/race-info.h"
#include "player/player-damage.h"
#include "player/player-realm.h"
#include "racial/racial-vampire.h"
#include "spell-kind/spells-detection.h"
#include "spell-kind/spells-genocide.h"
#include "spell-kind/spells-launcher.h"
#include "spell-kind/spells-neighbor.h"
#include "spell-kind/spells-perception.h"
#include "spell-kind/spells-sight.h"
#include "spell-kind/spells-specific-bolt.h"
#include "spell-realm/spells-death.h"
#include "spell/spells-diceroll.h"
#include "spell/spells-summon.h"
#include "status/body-improvement.h"
#include "status/buff-setter.h"
#include "system/player-type-definition.h"
#include "target/target-getter.h"
#include "util/dice.h"
#include <fmt/format.h>

namespace {
/*!
 * @brief モンスター消滅・抹殺・周辺抹殺の威力を、プレイヤーの職業とレベルから求める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 威力
 * @details 暗黒領域を第一領域・第二領域のどちらとして使うかで、職業の得意さの段階を引き分ける
 */
int calc_genocide_power(PlayerType *player_ptr)
{
    const auto position = PlayerRealm(player_ptr).position_of(RealmType::DEATH);
    const auto aptitude = PlayerRealm::get_aptitude(RealmType::DEATH, position);
    return DeathSpellPower::get_genocide_power(PlayerLevel::get_instance().current(), aptitude);
}
}

/*!
 * @brief 暗黒領域魔法の各処理を行う
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param spell 魔法ID
 * @param mode 処理内容 (SpellProcessType::NAME / SPELL_DESC / SpellProcessType::INFO / SpellProcessType::CAST)
 * @return SpellProcessType::NAME / SPELL_DESC / SpellProcessType::INFO 時には文字列を返す。SpellProcessType::CAST時は tl::nullopt を返す。
 */
tl::optional<std::string> do_death_spell(PlayerType *player_ptr, SPELL_IDX spell, SpellProcessType mode)
{
    bool info = mode == SpellProcessType::INFO;
    bool cast = mode == SpellProcessType::CAST;

    const auto plev = PlayerLevel::get_instance().current();

    switch (spell) {
    case 0: {
        POSITION rad = DETECT_RAD_DEFAULT;

        if (info) {
            return info_radius(rad);
        }

        if (cast) {
            detect_monsters_evil(player_ptr, rad);
        }
    } break;

    case 1: {
        const Dice dice(3 + (plev - 1) / 5, 4);
        POSITION rad = 0;

        if (info) {
            return info_damage(dice);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            /*
             * A radius-0 ball may (1) be aimed at
             * objects etc., and will affect them;
             * (2) may be aimed at ANY visible
             * monster, unlike a 'bolt' which must
             * travel to the monster.
             */

            fire_ball(player_ptr, AttributeType::HELL_FIRE, dir, dice.roll(), rad);

            if (one_in_(5)) {
                /* Special effect first */
                int effect = randint1(1000);

                if (effect == 666) {
                    fire_ball_hide(player_ptr, AttributeType::DEATH_RAY, dir, plev * 200, 0);
                } else if (effect < 500) {
                    fire_ball_hide(player_ptr, AttributeType::TURN_ALL, dir, plev, 0);
                } else if (effect < 800) {
                    fire_ball_hide(player_ptr, AttributeType::OLD_CONF, dir, plev, 0);
                } else {
                    fire_ball_hide(player_ptr, AttributeType::STUN, dir, plev, 0);
                }
            }
        }
    } break;

    case 2: {
        const auto dam = DeathSpellPower::get_dark_mist_damage(plev);
        constexpr auto rad = 2;

        if (info) {
            return info_damage(dam);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_ball(player_ptr, AttributeType::DARK, dir, dam, rad);
        }
    } break;

    case 3: {
        constexpr auto base = 50;
        const Dice dice(1, 50);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            DeathSpellCaster::cast_undead_mind(player_ptr, base + dice.roll());
        }
    } break;

    case 4: {
        constexpr auto base = 50;
        const Dice dice(1, 50);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            DeathSpellCaster::cast_undead_eyes(player_ptr, base + dice.roll());
        }
    } break;

    case 5: {
        constexpr auto base = 80;
        const Dice dice(1, 80);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            set_tim_regen(player_ptr, base + dice.roll(), false);
        }
    } break;

    case 6: {
        if (info) {
            return info_damage(VampiricDrain::get_damage(plev));
        }

        if (cast) {
            if (!VampiricDrain::bite(player_ptr, true)) {
                return tl::nullopt;
            }
        }
    } break;

    case 7: {
        if (cast) {
            DeathSpellCaster::summon_bones(player_ptr);
        }
    } break;

    case 8: {
        const Dice dice(3, 6);
        POSITION rad = (plev < 30) ? 2 : 3;
        int base;

        if (PlayerClass(player_ptr).is_wizard()) {
            base = plev + plev / 2;
        } else {
            base = plev + plev / 4;
        }

        if (info) {
            return info_damage(dice, base);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_ball(player_ptr, AttributeType::HYPODYNAMIA, dir, dice.roll() + base, rad);
        }
    } break;

    case 9: {
        const auto dice = DeathSpellPower::get_dark_bolt_dice(plev);

        if (info) {
            return info_damage(dice);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_bolt_or_beam(player_ptr, beam_chance(player_ptr), AttributeType::DARK, dir, dice.roll());
        }
    } break;

    case 10: {
        constexpr auto base = 20;
        const Dice dice(1, 20);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            DeathSpellCaster::cast_undead_shroud(player_ptr, base + dice.roll());
        }
    } break;

    case 11: {
        const auto dam = DeathSpellPower::get_vampiric_bolt_damage(plev);

        if (info) {
            return info_damage(dam);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            if (hypodynamic_bolt(player_ptr, dir, dam)) {
                chg_virtue(player_ptr, Virtue::SACRIFICE, -1);
                chg_virtue(player_ptr, Virtue::VITALITY, -1);

                hp_player(player_ptr, dam);
                VampiricDrain::gain_nutrition(player_ptr, dam);
            }
        }
    } break;

    case 12: {
        const auto power = calc_genocide_power(player_ptr);

        if (info) {
            return info_power(power);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_ball_hide(player_ptr, AttributeType::GENOCIDE, dir, power, 0);
        }
    } break;

    case 13: {
        if (cast) {
            if (randint1(50) > plev) {
                if (!ident_spell(player_ptr, false)) {
                    return tl::nullopt;
                }
            } else {
                if (!identify_fully(player_ptr, false)) {
                    return tl::nullopt;
                }
            }
        }
    } break;

    case 14: {
        if (cast) {
            animate_dead(player_ptr, 0, player_ptr->y, player_ptr->x);
        }
    } break;

    case 15: {
        const auto dice = DeathSpellPower::get_nether_wave_dice(plev);

        if (info) {
            return info_damage(dice);
        }

        if (cast) {
            const auto result = project_all_los_with_result(player_ptr, AttributeType::HYPODYNAMIA, dice.roll());
            const auto heal = DeathSpellPower::calc_nether_wave_heal(result.lost_hp, plev);
            if (heal > 0) {
                hp_player(player_ptr, heal);
            }
        }
    } break;

    case 16: {
        if (info) {
            return KWD_RANDOM;
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            cast_invoke_spirits(player_ptr, dir);
        }
    } break;

    case 17: {
        constexpr auto base = 20;
        const Dice dice(1, 20);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            DeathRealmEffect::set_dark_aura(player_ptr, base + dice.roll(), false);
        }
    } break;

    case 18: {
        const auto dam = DeathSpellPower::get_dark_grasp_damage(plev);
        constexpr auto rad = 0;

        if (info) {
            return info_damage(dam);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_ball(player_ptr, AttributeType::DARK, dir, dam, rad);
        }
    } break;

    case 19: {
        constexpr auto base = 20;
        const Dice dice(1, 20);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            DeathRealmEffect::set_reaper_hand(player_ptr, base + dice.roll(), false);
        }
    } break;

    case 20: {
        const auto base = 10 + plev / 2;
        const Dice dice(1, 10 + plev / 2);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            set_mimic(player_ptr, base + dice.roll(), MimicKindType::VAMPIRE, false);
        }
    } break;

    case 21: {
        int dam = 100;

        if (info) {
            return fmt::format("{}3*{}", KWD_DAM, dam);
        }

        if (cast) {
            int i;

            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            chg_virtue(player_ptr, Virtue::SACRIFICE, -1);
            chg_virtue(player_ptr, Virtue::VITALITY, -1);

            for (i = 0; i < 3; i++) {
                if (hypodynamic_bolt(player_ptr, dir, dam)) {
                    hp_player(player_ptr, dam);
                }
            }
        }
    } break;

    case 22: {
        const auto power = calc_genocide_power(player_ptr);

        if (info) {
            return info_power(power);
        }

        if (cast) {
            symbol_genocide(player_ptr, power, true);
        }
    } break;

    case 23: {
        const auto dam = DeathSpellPower::get_soul_incineration_damage(plev);
        POSITION rad = 4;

        if (info) {
            return info_damage(dam);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_ball(player_ptr, AttributeType::HELL_FIRE, dir, dam, rad);
        }
    } break;

    case 24: {
        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            death_ray(player_ptr, dir, plev);
        }
    } break;

    case 25:
        if (cast) {
            cast_summon_undead(player_ptr, (plev * 3) / 2);
        }
        break;

    case 26: {
        constexpr auto rad = DETECT_RAD_DEFAULT;

        if (info) {
            return info_radius(rad);
        }

        if (cast) {
            DeathSpellCaster::detect_nonliving(player_ptr);
        }
    } break;

    case 27: {
        const auto power = calc_genocide_power(player_ptr);

        if (info) {
            return info_power(power);
        }

        if (cast) {
            mass_genocide(player_ptr, power, true);
        }
    } break;

    case 28: {
        const auto base = DeathSpellPower::get_darkness_storm_base(plev);
        const auto dice = DeathSpellPower::get_darkness_storm_dice();
        constexpr auto rad = 4;

        if (info) {
            return info_damage(dice, base);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_ball(player_ptr, AttributeType::DARK, dir, base + dice.roll(), rad);
        }
    } break;

    case 29: {
        const auto dam = DeathSpellPower::get_death_breath_damage(player_ptr->chp);
        constexpr auto rad = 3;

        if (info) {
            return info_damage(dam);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_breath(player_ptr, AttributeType::HYPODYNAMIA, dir, dam, rad);
        }
    } break;

    case 30: {
        int dam = 666;
        POSITION rad = 3;

        if (info) {
            return info_damage(dam);
        }

        if (cast) {
            const auto dir = get_aim_dir(player_ptr);
            if (!dir) {
                return tl::nullopt;
            }

            fire_ball(player_ptr, AttributeType::HELL_FIRE, dir, dam, rad);
            take_hit(player_ptr, DAMAGE_USELIFE, 20 + randint1(30), _("地獄の劫火の呪文を唱えた疲労", "the strain of casting Hellfire"));
        }
    } break;

    case 31: {
        int base = plev / 2;
        const Dice dice(1, plev / 2);

        if (info) {
            return info_duration(base, dice);
        }

        if (cast) {
            set_wraith_form(player_ptr, dice.roll() + base, false);
        }
    } break;
    }

    return "";
}
