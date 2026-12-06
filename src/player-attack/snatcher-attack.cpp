/*!
 * @file snatcher-attack.cpp
 * @brief 憑依術師が武器を持たずに、憑依先モンスターの打撃で近接攻撃する処理
 * @details XAngband の py_attack_monster() を移植したもの。
 */

#include "player-attack/snatcher-attack.h"
#include "combat/attack-accuracy.h"
#include "core/stuff-handler.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "floor/geometry.h"
#include "hpmp/hp-mp-processor.h"
#include "inventory/inventory-slot-types.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "mind/mind-snatcher.h"
#include "monster-attack/monster-attack-effect.h"
#include "monster-attack/monster-attack-table.h"
#include "monster-race/race-flags-resistance.h"
#include "monster/monster-damage.h"
#include "monster/monster-describer.h"
#include "monster/monster-status-setter.h"
#include "monster/monster-status.h"
#include "player/player-damage.h"
#include "player/attack-defense-types.h"
#include "spell-kind/earthquake.h"
#include "spell-kind/spells-teleport.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/gamevalue.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "util/bit-flags-calculator.h"
#include "util/dice.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <fmt/format.h>
#include <string>

namespace {

/*! 打撃メソッドごとの攻撃メッセージ。{} には対象の名前が入る */
struct SnatcherBlowMethodInfo {
    RaceBlowMethodType method;
    const char *act; //!< 攻撃メッセージ
    bool touched; //!< 相手に直接触れる攻撃か (触れると相手のオーラの反撃を受ける)
    bool is_melee; //!< 外れた際に「ミス」と表示するか
};

constexpr SnatcherBlowMethodInfo BLOW_METHOD_TABLE[] = {
    { RaceBlowMethodType::HIT, _("{}を殴った。", "hits {}."), true, true },
    { RaceBlowMethodType::TOUCH, _("{}を触った。", "touches {}."), true, true },
    { RaceBlowMethodType::PUNCH, _("{}をパンチした。", "punches {}."), true, true },
    { RaceBlowMethodType::KICK, _("{}を蹴った。", "kicks {}."), true, true },
    { RaceBlowMethodType::CLAW, _("{}をひっかいた。", "claws {}."), true, true },
    { RaceBlowMethodType::BITE, _("{}を噛んだ。", "bites {}."), true, true },
    { RaceBlowMethodType::STING, _("{}を刺した。", "stings {}."), true, true },
    { RaceBlowMethodType::SLASH, _("{}を斬った。", "slashs {}."), false, true },
    { RaceBlowMethodType::BUTT, _("{}を角で突いた。", "butts {}."), true, true },
    { RaceBlowMethodType::CRUSH, _("{}に体当りした。", "crushes {}."), true, true },
    { RaceBlowMethodType::ENGULF, _("{}を飲み込んだ。", "engulfs {}."), true, true },
    { RaceBlowMethodType::CHARGE, _("{}に請求書をよこした。", "charges {}."), false, true },
    { RaceBlowMethodType::CRAWL, _("{}の体の上を這い回った。", "crawls on {}."), true, false },
    { RaceBlowMethodType::DROOL, _("{}によだれをたらした。", "drools on {}."), false, false },
    { RaceBlowMethodType::SPIT, _("{}に唾を吐いた。", "spits on {}."), false, false },
    { RaceBlowMethodType::EXPLODE, _("爆発した。", "explodes."), false, false },
    { RaceBlowMethodType::GAZE, _("{}をにらんだ。", "gazes at {}."), false, false },
    { RaceBlowMethodType::WAIL, _("{}に泣きついた。", "wails at {}."), false, false },
    { RaceBlowMethodType::SPORE, _("{}に胞子を飛ばした。", "releases spores at {}."), false, false },
    { RaceBlowMethodType::XXX4, _("{}にXXX4を飛ばした。", "projects XXX4's at {}."), false, false },
    { RaceBlowMethodType::BEG, _("{}に金をせがんだ。", "begs {} for money."), false, false },
    { RaceBlowMethodType::INSULT, _("{}を侮辱した。", "insults {}."), false, false },
    { RaceBlowMethodType::MOAN, _("{}にむかってうめいた。", "moans at {}."), false, false },
    { RaceBlowMethodType::SHOW, _("{}にむかって歌った。", "sings to {}."), false, false },
};

const SnatcherBlowMethodInfo *find_blow_method_info(RaceBlowMethodType method)
{
    for (const auto &info : BLOW_METHOD_TABLE) {
        if (info.method == method) {
            return &info;
        }
    }

    return nullptr;
}

/*! 打撃の効果から決まる、ダメージの属性と特殊処理 */
struct SnatcherBlowEffect {
    AttributeType attribute = AttributeType::MISSILE; //!< ダメージの属性。ダメージを与えない場合は MAX
    bool reduced_by_ac = false; //!< ACによりダメージが軽減されるか
    bool drain_life = false; //!< 生命力吸収で自分のHPを回復するか
    bool shatter = false; //!< 地震を起こすか
    bool steal = false; //!< 盗んで逃げることがあるか
    bool no_damage = false; //!< ダメージを与えないか
};

SnatcherBlowEffect analyze_blow_effect(RaceBlowEffectType effect)
{
    SnatcherBlowEffect result;
    switch (effect) {
    case RaceBlowEffectType::NONE:
        result.no_damage = true;
        break;
    case RaceBlowEffectType::HURT:
    case RaceBlowEffectType::SUPERHURT: // XAngband には無い効果。通常の物理打撃として扱う
    case RaceBlowEffectType::STUN: // 同上
    case RaceBlowEffectType::INERTIA: // 同上
        result.reduced_by_ac = true;
        break;
    case RaceBlowEffectType::POISON:
    case RaceBlowEffectType::DISEASE:
        result.attribute = AttributeType::POIS;
        break;
    case RaceBlowEffectType::UN_BONUS:
    case RaceBlowEffectType::UN_POWER:
        result.attribute = AttributeType::DISENCHANT;
        break;
    case RaceBlowEffectType::EAT_FOOD:
    case RaceBlowEffectType::EAT_LITE:
        result.no_damage = true;
        break;
    case RaceBlowEffectType::EAT_ITEM:
    case RaceBlowEffectType::EAT_GOLD:
        result.no_damage = true;
        result.steal = true;
        break;
    case RaceBlowEffectType::ACID:
        result.attribute = AttributeType::ACID;
        break;
    case RaceBlowEffectType::ELEC:
        result.attribute = AttributeType::ELEC;
        break;
    case RaceBlowEffectType::FIRE:
        result.attribute = AttributeType::FIRE;
        break;
    case RaceBlowEffectType::COLD:
        result.attribute = AttributeType::COLD;
        break;
    case RaceBlowEffectType::BLIND:
    case RaceBlowEffectType::LOSE_STR:
    case RaceBlowEffectType::LOSE_INT:
    case RaceBlowEffectType::LOSE_WIS:
    case RaceBlowEffectType::LOSE_DEX:
    case RaceBlowEffectType::LOSE_CON:
    case RaceBlowEffectType::LOSE_CHR:
    case RaceBlowEffectType::LOSE_ALL:
        break;
    case RaceBlowEffectType::CONFUSE:
        result.attribute = AttributeType::CONFUSION;
        break;
    case RaceBlowEffectType::TERRIFY:
        result.attribute = AttributeType::TURN_ALL;
        break;
    case RaceBlowEffectType::PARALYZE:
        result.attribute = AttributeType::OLD_SLEEP;
        break;
    case RaceBlowEffectType::SHATTER:
        result.shatter = true;
        break;
    case RaceBlowEffectType::EXP_10:
    case RaceBlowEffectType::EXP_20:
    case RaceBlowEffectType::EXP_40:
    case RaceBlowEffectType::EXP_80:
        result.attribute = AttributeType::NETHER;
        break;
    case RaceBlowEffectType::TIME:
        result.attribute = AttributeType::TIME;
        break;
    case RaceBlowEffectType::DR_LIFE:
        result.attribute = AttributeType::HYPODYNAMIA;
        result.drain_life = true;
        break;
    case RaceBlowEffectType::CHAOS: // XAngband には無い効果
        result.attribute = AttributeType::CHAOS;
        break;
    default:
        result.no_damage = true;
        break;
    }

    return result;
}

/*!
 * @brief 触れた攻撃で、手の輝き(混乱の接触攻撃)があれば対象を混乱させる
 */
void apply_confusing_touch(PlayerType *player_ptr, MONSTER_IDX m_idx, const std::string &m_name)
{
    auto &floor = *player_ptr->current_floor_ptr;
    auto &monster = floor.m_list[m_idx];
    auto &monrace = monster.get_monrace();
    player_ptr->special_attack &= ~(ATTACK_CONFUSE);
    msg_print(_("手の輝きがなくなった。", "Your hands stop glowing."));
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    const auto name = str_upcase_first(m_name);
    if (monrace.resistance_flags.has(MonsterResistanceType::NO_CONF)) {
        if (monster.ml) {
            monrace.r_resistance_flags.set(MonsterResistanceType::NO_CONF);
        }

        msg_print(_("{}には効果がなかった。", "{} is unaffected."), name);
    } else if (evaluate_percent(monrace.level)) {
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), name);
    } else {
        msg_print(_("{}は混乱したようだ。", "{} appears confused."), name);
        (void)set_monster_confused(floor, m_idx, static_cast<TIME_EFFECT>(monster.get_remaining_confusion() + 10 + randint0(player_ptr->lev) / 5));
    }
}

}

/*!
 * @brief 憑依術師が武器を持たずに近接攻撃する (憑依先モンスターの打撃を使う)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 攻撃対象のY座標
 * @param x 攻撃対象のX座標
 * @param fear 攻撃対象が恐怖したかの参照 (物理打撃のダメージ処理で更新する)
 * @param mdeath 攻撃対象が死んだかの参照
 */
void exe_snatcher_attack(PlayerType *player_ptr, POSITION y, POSITION x, bool *fear, bool *mdeath)
{
    auto &floor = *player_ptr->current_floor_ptr;
    const auto m_idx = floor.grid_array[y][x].m_idx;
    if (m_idx == 0) {
        return;
    }

    const auto &body = get_snatcher_monrace(player_ptr);
    if (body.behavior_flags.has(MonsterBehaviorType::NEVER_BLOW)) {
        msg_print(_("この身体では攻撃できない。", "This body cannot attack."));
        return;
    }

    auto &target = floor.m_list[m_idx];
    const auto &target_race = target.get_monrace();
    const auto is_visible = is_seen(player_ptr, target);
    const auto m_name = monster_desc(player_ptr, target, 0);

    // 攻撃を受けたモンスターは目を覚ます
    (void)set_monster_csleep(floor, m_idx, 0);
    if (target_race.brightness_flags.has_any_of({ MonsterBrightnessType::HAS_LITE_1, MonsterBrightnessType::HAS_LITE_2 })) {
        DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::MONSTER_LITE);
    }

    const auto ac = target_race.ac;
    // 素手の攻撃 (自然攻撃) と同じ基礎補正を使う。to_h[0] / to_d[0] は to_h_m / to_d_m と同じ腕力・朦朧などを含むため、加えると二重になる
    const auto chance = player_ptr->skill_thn + (player_ptr->to_h_m * BTH_PLUS_ADJ);
    const auto rlev = player_ptr->lev * 2;
    auto blinked = false;
    for (auto i = 0; i < MAX_NUM_BLOWS; i++) {
        const auto &blow = body.blows[i];

        // プレイヤーが死んだか、対象が死んだ・動いた・離れた (地震など) なら、残りの打撃は行わない
        const auto player_pos = player_ptr->get_position();
        if (player_ptr->is_dead || (floor.grid_array[y][x].m_idx != m_idx) || (Grid::calc_distance(player_pos, Pos2D(y, x)) > 1)) {
            break;
        }

        if (blow.method == RaceBlowMethodType::NONE) {
            break;
        }

        const auto *method_info = find_blow_method_info(blow.method);
        if (!test_hit_norm(player_ptr, chance, ac, is_visible)) {
            if ((method_info != nullptr) && method_info->is_melee) {
                sound(SoundKind::MISS);
                msg_print(_("ミス！ {}にかわされた。", "You miss {}."), m_name);
            }

            continue;
        }

        auto touched = false;
        auto explode = false;
        if (method_info != nullptr) {
            touched = method_info->touched;
            explode = (blow.method == RaceBlowMethodType::EXPLODE);
            const auto act = fmt::format(fmt::runtime(method_info->act), m_name);
            msg_print(str_upcase_first(act));
        }

        // 補正が出目を下回っても、ダメージは負にならない (負にすると対象を回復させてしまう)
        auto damage = std::max(0, player_ptr->to_d_m + blow.damage_dice.roll());
        const auto effect = analyze_blow_effect(blow.effect);
        if (effect.reduced_by_ac) {
            damage -= (damage * std::min<int>(ac, 150) / 250);
        }

        if (effect.steal && one_in_(2)) {
            blinked = true;
        }

        if (effect.no_damage || explode) {
            continue;
        }

        // ダメージの確定は、物理打撃と属性攻撃のそれぞれ1か所でのみ行う。
        // 無敵の貫通判定は1打につき1回だけ (物理打撃は mon_damage_mod、属性攻撃は project() の内部)。
        const auto quake_damage = damage;
        const auto hp_before = target.hp;
        auto target_died = false;
        if (effect.attribute == AttributeType::MISSILE) {
            // 物理打撃は、通常の近接攻撃と同じ経路でダメージを与える。
            // project() の MISSILE は、RESIST_ALL の対象に完全に無効にされ、軽減後のダメージも0になってしまうため。
            damage = mon_damage_mod(player_ptr, target, damage, false);
            if (AngbandWorld::get_instance().wizard) {
                msg_print(_("{}/{} のダメージを与えた。", "You do {} (out of {}) damage."), damage, target.hp);
            }

            MonsterDamageProcessor mdp(player_ptr, m_idx, damage, fear, AttributeType::ATTACK);
            target_died = mdp.mon_take_hit("");
        } else {
            const auto project_dam = (effect.attribute == AttributeType::OLD_SLEEP) ? rlev : damage;
            (void)project(player_ptr, 0, 0, y, x, project_dam, effect.attribute, PROJECT_KILL | PROJECT_STOP);
            target_died = (floor.grid_array[y][x].m_idx != m_idx);
        }

        // 実際に与えたダメージ (対象のHPの減少量) で吸血回復する
        if (effect.drain_life && target_race.has_living_flag()) {
            const auto dealt = std::max(0, target_died ? hp_before : (hp_before - target.hp));
            if (dealt > 2) {
                const auto did_heal = player_ptr->chp < player_ptr->mhp;
                const auto heal = (dealt >= 6) ? Dice::roll(4, dealt / 6) : 0;
                (void)hp_player(player_ptr, heal);
                if (did_heal) {
                    msg_print(_("{}から生命力を吸い取った！", "Drains life from {}!"), m_name);
                }
            }
        }

        if (target_died) {
            *mdeath = true;
            break;
        }

        // 対象が生きていれば、混乱の接触攻撃と、オーラによる反撃を処理する
        if (touched && any_bits(player_ptr->special_attack, ATTACK_CONFUSE)) {
            apply_confusing_touch(player_ptr, m_idx, m_name);
        }

        if (touched) {
            touch_zap_player(target, player_ptr);
        }

        // 地震は、打撃とその反応を終えた後に起こす (対象やプレイヤーが動く・死ぬ可能性があるため、次の打撃の前に再確認する)
        if (effect.shatter && (quake_damage > 23) && !player_ptr->is_dead) {
            (void)earthquake(player_ptr, player_ptr->get_position(), 8);
        }
    }

    *mdeath = (floor.grid_array[y][x].m_idx != m_idx);
    if (blinked && !player_ptr->is_dead) {
        msg_print(_("笑って逃げた！", "Flees laughing!"));
        teleport_player(player_ptr, MAX_PLAYER_SIGHT * 2 + 5, TELEPORT_SPONTANEOUS);
    }
}
