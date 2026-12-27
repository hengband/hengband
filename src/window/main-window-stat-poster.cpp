/*!
 * @file main-window-stat-poster.cpp
 * @brief メインウィンドウの能力値・状態の表示
 */

#include "window/main-window-stat-poster.h"
#include "io/input-key-requester.h"
#include "locale/multibyte-char.h"
#include "mind/stances-table.h"
#include "monster/monster-status.h"
#include "player-base/player-class.h"
#include "player-base/player-dancer.h"
#include "player-info/bluemage-data.h"
#include "player-info/mane-data-type.h"
#include "player-info/monk-data-type.h"
#include "player-info/ninja-data-type.h"
#include "player-info/samurai-data-type.h"
#include "player-info/sniper-data-type.h"
#include "player/attack-defense-types.h"
#include "player/digestion-processor.h"
#include "player/player-realm.h"
#include "player/player-status-table.h"
#include "player/player-status.h"
#include "realm/realm-hex-numbers.h"
#include "realm/realm-types.h"
#include "spell-realm/spells-hex.h"
#include "status/element-resistance.h"
#include "system/floor/floor-info.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "timed-effect/timed-effects.h"
#include "view/status-bars-table.h"
#include "window/main-window-row-column.h"
#include "world/world.h"
#include <fmt/format.h>

/*!
 * @brief プレイヤー能力値を描画する / Print character stat in given row, column
 * @param stat 描画するステータスのID
 */
void print_stat(PlayerType *player_ptr, int stat)
{
    if (player_ptr->stat_cur[stat] < player_ptr->stat_max[stat]) {
        put_str(stat_names_reduced[stat], ROW_STAT + stat, 0);
        c_put_str(TERM_YELLOW, cnv_stat(player_ptr->stat_use[stat]), ROW_STAT + stat, COL_STAT + 6);
    } else {
        put_str(stat_names[stat], ROW_STAT + stat, 0);
        c_put_str(TERM_L_GREEN, cnv_stat(player_ptr->stat_use[stat]), ROW_STAT + stat, COL_STAT + 6);
    }

    if (player_ptr->stat_max[stat] != player_ptr->stat_max_max[stat]) {
        return;
    }

#ifdef JP
    /* 日本語にかぶらないように表示位置を変更 */
    put_str("!", ROW_STAT + stat, 5);
#else
    put_str("!", ROW_STAT + stat, 3);
#endif
}

/*!
 * @brief プレイヤーの負傷状態を表示する
 */
void print_cut(PlayerType *player_ptr)
{
    const auto &player_cut = player_ptr->effects()->cut();
    if (!player_cut.is_active()) {
        put_str("            ", ROW_CUT, COL_CUT);
        return;
    }

    auto [color, stat] = player_cut.get_expr();
    c_put_str(color, stat, ROW_CUT, COL_CUT);
}

/*!
 * @brief プレイヤーの朦朧状態を表示する
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_stun(PlayerType *player_ptr)
{
    const auto &player_stun = player_ptr->effects()->stun();
    if (!player_stun.is_active()) {
        put_str("            ", ROW_STUN, COL_STUN);
        return;
    }

    const auto &[color, stat] = player_stun.get_expr();
    c_put_str(color, stat, ROW_STUN, COL_STUN);
}

/*!
 * @brief プレイヤーの空腹状態を表示する / Prints status of hunger
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_hunger(PlayerType *player_ptr)
{
    if (AngbandWorld::get_instance().wizard && player_ptr->current_floor_ptr->inside_arena) {
        return;
    }

    if (player_ptr->food < PY_FOOD_FAINT) {
        c_put_str(TERM_RED, _("衰弱  ", "Weak  "), ROW_HUNGRY, COL_HUNGRY);
        return;
    }

    if (player_ptr->food < PY_FOOD_WEAK) {
        c_put_str(TERM_ORANGE, _("衰弱  ", "Weak  "), ROW_HUNGRY, COL_HUNGRY);
        return;
    }

    if (player_ptr->food < PY_FOOD_ALERT) {
        c_put_str(TERM_YELLOW, _("空腹  ", "Hungry"), ROW_HUNGRY, COL_HUNGRY);
        return;
    }

    if (player_ptr->food < PY_FOOD_FULL) {
        c_put_str(TERM_L_GREEN, "      ", ROW_HUNGRY, COL_HUNGRY);
        return;
    }

    if (player_ptr->food < PY_FOOD_MAX) {
        c_put_str(TERM_L_GREEN, _("満腹  ", "Full  "), ROW_HUNGRY, COL_HUNGRY);
        return;
    }

    c_put_str(TERM_GREEN, _("食過ぎ", "Gorged"), ROW_HUNGRY, COL_HUNGRY);
}

/*!
 * @brief プレイヤーの行動状態を表示する / Prints Searching, Resting, Paralysis, or 'count' status
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details
 * Display is always exactly 10 characters wide (see below)
 * This function was a major bottleneck when resting, so a lot of
 * the text formatting code was optimized in place below.
 */
void print_state(PlayerType *player_ptr)
{
    const auto &[text, attr] = describe_player_state(player_ptr);
    c_put_str(attr, text, ROW_STATE, COL_STATE);
}

/*!
 * @brief 行動状態欄に表示する文字列と色を求める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 表示文字列 (5桁に整形済み) と表示色
 */
std::pair<std::string, TERM_COLOR> describe_player_state(PlayerType *player_ptr)
{
    TERM_COLOR attr = TERM_WHITE;
    std::string text;
    if (command_rep) {
        if (command_rep > 999) {
            text = fmt::format("{:2}00", command_rep / 100);
        } else {
            text = fmt::format("  {:2}", command_rep);
        }

        auto state = fmt::format("{:>5}", str_prefix_by_width(text, 5));
        return { std::move(state), attr };
    }

    switch (player_ptr->action) {
    case ACTION_SEARCH: {
        text = _("探索", "Sear");
        break;
    }
    case ACTION_REST:
        if (player_ptr->resting > 0) {
            text = fmt::format("{:4}", player_ptr->resting);
        } else if (player_ptr->resting == COMMAND_ARG_REST_FULL_HEALING) {
            text = "****";
        } else if (player_ptr->resting == COMMAND_ARG_REST_UNTIL_DONE) {
            text = "&&&&";
        } else {
            text = "    ";
        }

        break;

    case ACTION_LEARN: {
        text = _("学習", "lear");
        auto bluemage_data = PlayerClass(player_ptr).get_specific_data<BluemageData>();
        if (bluemage_data->new_magic_learned) {
            attr = TERM_L_RED;
        }
        break;
    }
    case ACTION_FISH: {
        text = _("釣り", "fish");
        break;
    }
    case ACTION_MONK_STANCE: {
        if (auto stance = PlayerClass(player_ptr).get_monk_stance();
            stance != MonkStanceType::NONE) {
            switch (stance) {
            case MonkStanceType::GENBU:
                attr = TERM_GREEN;
                break;
            case MonkStanceType::BYAKKO:
                attr = TERM_WHITE;
                break;
            case MonkStanceType::SEIRYU:
                attr = TERM_L_BLUE;
                break;
            case MonkStanceType::SUZAKU:
                attr = TERM_L_RED;
                break;
            default:
                break;
            }
            text = monk_stances[enum2i(stance) - 1].desc;
        }
        break;
    }
    case ACTION_SAMURAI_STANCE: {
        if (auto stance = PlayerClass(player_ptr).get_samurai_stance();
            stance != SamuraiStanceType::NONE) {
            text = samurai_stances[enum2i(stance) - 1].desc;
        }
        break;
    }
    case ACTION_SING: {
        text = _("歌  ", "Sing");
        break;
    }
    case ACTION_HAYAGAKE: {
        text = _("速駆", "Fast");
        break;
    }
    case ACTION_SPELL: {
        text = _("詠唱", "Spel");
        break;
    }
    default: {
        if (const PlayerDancer dancer(player_ptr); dancer.is_dancer()) {
            // 拍を出し、観客の多さを色で示す
            text = fmt::format("{}{:>3}", PlayerDancer::get_dance_short_name(dancer.get_dance()), dancer.get_beat());
            const auto audience = dancer.get_audience();
            attr = audience == 0 ? TERM_WHITE : (audience < 5 ? TERM_YELLOW : TERM_L_RED);
            if (dancer.is_breathless()) {
                attr = TERM_L_DARK;
            }

            break;
        }

        text = "    ";
        break;
    }
    }

    auto state = fmt::format("{:>5}", str_prefix_by_width(text, 5));
    return { std::move(state), attr };
}

/*!
 * @brief プレイヤーの行動速度を表示する
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_speed(PlayerType *player_ptr)
{
    const auto &[wid, hgt] = term_get_size();
    auto col_speed = wid + COL_SPEED;
    auto row_speed = hgt + ROW_SPEED;
    const auto &[buf, attr] = describe_player_speed(player_ptr);
    c_put_str(attr, fmt::format("{:<9}", buf), row_speed, col_speed);
}

/*!
 * @brief 速度欄に表示する文字列と色を求める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 表示文字列 (整形前) と表示色
 */
std::pair<std::string, TERM_COLOR> describe_player_speed(PlayerType *player_ptr)
{
    const auto speed = player_ptr->pspeed - STANDARD_SPEED;
    const auto &floor = *player_ptr->current_floor_ptr;
    bool is_player_fast = is_fast(player_ptr);
    std::string buf;
    TERM_COLOR attr = TERM_WHITE;
    const auto is_slow = player_ptr->effects()->deceleration().is_active();
    if (speed > 0) {
        if (player_ptr->riding) {
            const auto &monster = floor.m_list[player_ptr->riding];
            if (monster.has_timed_effect(MonsterTimedEffect::FAST) && !monster.has_timed_effect(MonsterTimedEffect::SLOW)) {
                attr = TERM_L_BLUE;
            } else if (monster.has_timed_effect(MonsterTimedEffect::SLOW) && !monster.has_timed_effect(MonsterTimedEffect::FAST)) {
                attr = TERM_VIOLET;
            } else {
                attr = TERM_GREEN;
            }
        } else if ((is_player_fast && !is_slow) || player_ptr->lightspeed) {
            attr = TERM_YELLOW;
        } else if (is_slow && !is_player_fast) {
            attr = TERM_VIOLET;
        } else {
            attr = TERM_L_GREEN;
        }
        buf = fmt::format("{}(+{})", (player_ptr->riding ? _("乗馬", "Ride") : _("加速", "Fast")), speed);
    } else if (speed < 0) {
        if (player_ptr->riding) {
            const auto &monster = floor.m_list[player_ptr->riding];
            if (monster.has_timed_effect(MonsterTimedEffect::FAST) && !monster.has_timed_effect(MonsterTimedEffect::SLOW)) {
                attr = TERM_L_BLUE;
            } else if (monster.has_timed_effect(MonsterTimedEffect::SLOW) && !monster.has_timed_effect(MonsterTimedEffect::FAST)) {
                attr = TERM_VIOLET;
            } else {
                attr = TERM_RED;
            }
        } else if (is_player_fast && !is_slow) {
            attr = TERM_YELLOW;
        } else if (is_slow && !is_player_fast) {
            attr = TERM_VIOLET;
        } else {
            attr = TERM_L_UMBER;
        }
        buf = fmt::format("{}({})", (player_ptr->riding ? _("乗馬", "Ride") : _("減速", "Slow")), speed);
    } else if (player_ptr->riding) {
        attr = TERM_GREEN;
        buf = _("乗馬中", "Riding");
    }

    return { buf, attr };
}

/*!
 * @brief プレイヤーの呪文学習可能状態を表示する
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_study(PlayerType *player_ptr)
{
    const auto &[wid, hgt] = term_get_size();
    const auto col_study = wid + COL_STUDY;
    const auto row_study = hgt + ROW_STUDY;
    if (player_ptr->new_spells) {
        put_str(_("学習", "Stud"), row_study, col_study);
    } else {
        put_str("    ", row_study, col_study);
    }
}

/*!
 * @brief プレイヤーのものまね可能状態を表示する
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_imitation(PlayerType *player_ptr)
{
    const auto &[wid, hgt] = term_get_size();
    const auto col_study = wid + COL_STUDY;
    const auto row_study = hgt + ROW_STUDY;
    PlayerClass pc(player_ptr);
    if (!pc.equals(PlayerClassType::IMITATOR)) {
        return;
    }

    auto mane_data = pc.get_specific_data<mane_data_type>();

    if (mane_data->mane_list.size() == 0) {
        put_str("    ", row_study, col_study);
        return;
    }

    TERM_COLOR attr = mane_data->new_mane ? TERM_L_RED : TERM_WHITE;
    c_put_str(attr, _("まね", "Imit"), row_study, col_study);
}

/*!
 * @brief 画面下部に表示すべき呪術の呪文をリストアップする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param bar_flags 表示可否を決めるためのフラグ群
 */
static void add_hex_status_flags(PlayerType *player_ptr, StatusBarFlags &bar_flags)
{
    if (!PlayerRealm(player_ptr).is_realm_hex()) {
        return;
    }

    SpellHex spell_hex(player_ptr);
    if (spell_hex.is_spelling_specific(HEX_BLESS)) {
        bar_flags.set(BAR_BLESSED);
    }

    if (spell_hex.is_spelling_specific(HEX_DEMON_AURA)) {
        bar_flags.set(BAR_SHFIRE);
        bar_flags.set(BAR_REGENERATION);
    }

    if (spell_hex.is_spelling_specific(HEX_XTRA_MIGHT)) {
        bar_flags.set(BAR_MIGHT);
    }

    if (spell_hex.is_spelling_specific(HEX_DETECT_EVIL)) {
        bar_flags.set(BAR_ESP_EVIL);
    }

    if (spell_hex.is_spelling_specific(HEX_ICE_ARMOR)) {
        bar_flags.set(BAR_SHCOLD);
    }

    if (spell_hex.is_spelling_specific(HEX_RUNESWORD)) {
        bar_flags.set(BAR_RUNESWORD);
    }

    if (spell_hex.is_spelling_specific(HEX_BUILDING)) {
        bar_flags.set(BAR_BUILD);
    }

    if (spell_hex.is_spelling_specific(HEX_ANTI_TELE)) {
        bar_flags.set(BAR_ANTITELE);
    }

    if (spell_hex.is_spelling_specific(HEX_SHOCK_CLOAK)) {
        bar_flags.set(BAR_SHELEC);
    }

    if (spell_hex.is_spelling_specific(HEX_SHADOW_CLOAK)) {
        bar_flags.set(BAR_SHSHADOW);
    }

    if (spell_hex.is_spelling_specific(HEX_CONFUSION)) {
        bar_flags.set(BAR_ATTKCONF);
    }

    if (spell_hex.is_spelling_specific(HEX_EYE_FOR_EYE)) {
        bar_flags.set(BAR_EYEEYE);
    }

    if (spell_hex.is_spelling_specific(HEX_ANTI_MULTI)) {
        bar_flags.set(BAR_ANTIMULTI);
    }

    if (spell_hex.is_spelling_specific(HEX_VAMP_BLADE)) {
        bar_flags.set(BAR_VAMPILIC);
    }

    if (spell_hex.is_spelling_specific(HEX_ANTI_MAGIC)) {
        bar_flags.set(BAR_ANTIMAGIC);
    }

    if (spell_hex.is_spelling_specific(HEX_CURE_LIGHT) || spell_hex.is_spelling_specific(HEX_CURE_SERIOUS) || spell_hex.is_spelling_specific(HEX_CURE_CRITICAL)) {
        bar_flags.set(BAR_CURE);
    }

    const auto revenge_type = spell_hex.get_shown_revenge_type();
    if (revenge_type == SpellHexRevengeType::PATIENCE) {
        bar_flags.set(BAR_PATIENCE);
    }

    if (revenge_type == SpellHexRevengeType::REVENGE) {
        bar_flags.set(BAR_REVENGE);
    }
}

/*!
 * @brief 暗黒領域の時限効果のうち、下部の状態表示に出す項目を集める
 * @param has_night_sight 時限の暗視が続いているか
 * @param has_horror_resistance 時限のエルドリッチホラーへの耐性が続いているか
 * @param has_dark_aura 時限の暗黒のオーラが続いているか
 * @param has_reaper_hand 時限の死神の手が続いているか
 * @return 表示する項目のフラグ群 (添字は bar_definition_type)
 */
StatusBarFlags DeathRealmStatusBar::collect_flags(bool has_night_sight, bool has_horror_resistance, bool has_dark_aura, bool has_reaper_hand)
{
    StatusBarFlags bar_flags;
    bar_flags.set(BAR_NIGHTSIGHT, has_night_sight);
    bar_flags.set(BAR_RESHORROR, has_horror_resistance);
    bar_flags.set(BAR_SHDARK, has_dark_aura);
    bar_flags.set(BAR_REAPER, has_reaper_hand);
    return bar_flags;
}

/*!
 * @brief 下部の状態表示に出す項目を集める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 表示する項目のフラグ群 (添字は bar_definition_type)
 * @details 画面の状態表示とボット向けJSON出力が同じ判定を共有するために分けてある。
 */
StatusBarFlags collect_status_bar_flags(PlayerType *player_ptr)
{
    StatusBarFlags bar_flags;
    auto effects = player_ptr->effects();
    if (player_ptr->tsuyoshi) {
        bar_flags.set(BAR_TSUYOSHI);
    }

    if (effects->hallucination().is_active()) {
        bar_flags.set(BAR_HALLUCINATION);
    }

    if (player_ptr->effects()->blindness().is_active()) {
        bar_flags.set(BAR_BLINDNESS);
    }

    if (effects->paralysis().is_active()) {
        bar_flags.set(BAR_PARALYZE);
    }

    if (effects->confusion().is_active()) {
        bar_flags.set(BAR_CONFUSE);
    }

    if (effects->poison().is_active()) {
        bar_flags.set(BAR_POISONED);
    }

    if (player_ptr->tim_invis) {
        bar_flags.set(BAR_SENSEUNSEEN);
    }

    auto sniper_data = PlayerClass(player_ptr).get_specific_data<SniperData>();
    if (sniper_data && (sniper_data->concent >= CONCENT_RADAR_THRESHOLD)) {
        bar_flags.set(BAR_SENSEUNSEEN);
        bar_flags.set(BAR_NIGHTSIGHT);
    }

    if (is_time_limit_esp(player_ptr)) {
        bar_flags.set(BAR_TELEPATHY);
    }

    if (player_ptr->tim_regen) {
        bar_flags.set(BAR_REGENERATION);
    }

    if (player_ptr->tim_infra) {
        bar_flags.set(BAR_INFRAVISION);
    }

    if (effects->protection().is_active()) {
        bar_flags.set(BAR_PROTEVIL);
    }

    if (is_invuln(player_ptr)) {
        bar_flags.set(BAR_INVULN);
    }

    if (player_ptr->wraith_form) {
        bar_flags.set(BAR_WRAITH);
    }

    if (player_ptr->tim_pass_wall) {
        bar_flags.set(BAR_PASSWALL);
    }

    if (player_ptr->tim_reflect) {
        bar_flags.set(BAR_REFLECTION);
    }

    if (is_hero(player_ptr)) {
        bar_flags.set(BAR_HEROISM);
    }

    if (is_shero(player_ptr)) {
        bar_flags.set(BAR_BERSERK);
    }

    if (is_blessed(player_ptr)) {
        bar_flags.set(BAR_BLESSED);
    }

    if (player_ptr->magicdef) {
        bar_flags.set(BAR_MAGICDEFENSE);
    }

    if (effects->expand().is_active()) {
        bar_flags.set(BAR_EXPAND);
    }

    if (player_ptr->shield) {
        bar_flags.set(BAR_STONESKIN);
    }

    auto ninja_data = PlayerClass(player_ptr).get_specific_data<ninja_data_type>();
    if (ninja_data && ninja_data->kawarimi) {
        bar_flags.set(BAR_KAWARIMI);
    }

    if (player_ptr->special_defense & DEFENSE_ACID) {
        bar_flags.set(BAR_IMMACID);
    }

    if (is_oppose_acid(player_ptr)) {
        bar_flags.set(BAR_RESACID);
    }

    if (player_ptr->special_defense & DEFENSE_ELEC) {
        bar_flags.set(BAR_IMMELEC);
    }

    if (is_oppose_elec(player_ptr)) {
        bar_flags.set(BAR_RESELEC);
    }

    if (player_ptr->special_defense & DEFENSE_FIRE) {
        bar_flags.set(BAR_IMMFIRE);
    }

    if (is_oppose_fire(player_ptr)) {
        bar_flags.set(BAR_RESFIRE);
    }

    if (player_ptr->special_defense & DEFENSE_COLD) {
        bar_flags.set(BAR_IMMCOLD);
    }

    if (is_oppose_cold(player_ptr)) {
        bar_flags.set(BAR_RESCOLD);
    }

    if (is_oppose_pois(player_ptr)) {
        bar_flags.set(BAR_RESPOIS);
    }

    if (player_ptr->word_recall) {
        bar_flags.set(BAR_RECALL);
    }

    if (player_ptr->alter_reality) {
        bar_flags.set(BAR_ALTER);
    }

    if (effects->fear().is_active()) {
        bar_flags.set(BAR_AFRAID);
    }

    if (player_ptr->tim_res_time) {
        bar_flags.set(BAR_RESTIME);
    }

    if (player_ptr->multishadow) {
        bar_flags.set(BAR_MULTISHADOW);
    }

    if (player_ptr->special_attack & ATTACK_CONFUSE) {
        bar_flags.set(BAR_ATTKCONF);
    }

    if (player_ptr->resist_magic) {
        bar_flags.set(BAR_REGMAGIC);
    }

    if (player_ptr->ult_res) {
        bar_flags.set(BAR_ULTIMATE);
    }

    if (player_ptr->tim_levitation) {
        bar_flags.set(BAR_LEVITATE);
    }

    if (player_ptr->tim_res_nether) {
        bar_flags.set(BAR_RESNETH);
    }

    if (player_ptr->dustrobe) {
        bar_flags.set(BAR_DUSTROBE);
    }

    if (player_ptr->special_attack & ATTACK_FIRE) {
        bar_flags.set(BAR_ATTKFIRE);
    }

    if (player_ptr->special_attack & ATTACK_COLD) {
        bar_flags.set(BAR_ATTKCOLD);
    }

    if (player_ptr->special_attack & ATTACK_ELEC) {
        bar_flags.set(BAR_ATTKELEC);
    }

    if (player_ptr->special_attack & ATTACK_ACID) {
        bar_flags.set(BAR_ATTKACID);
    }

    if (player_ptr->special_attack & ATTACK_POIS) {
        bar_flags.set(BAR_ATTKPOIS);
    }

    if (ninja_data && ninja_data->s_stealth) {
        bar_flags.set(BAR_SUPERSTEALTH);
    }

    if (player_ptr->tim_sh_fire) {
        bar_flags.set(BAR_SHFIRE);
    }

    if (is_time_limit_stealth(player_ptr)) {
        bar_flags.set(BAR_STEALTH);
    }

    if (player_ptr->tim_sh_touki) {
        bar_flags.set(BAR_TOUKI);
    }

    if (player_ptr->tim_sh_holy) {
        bar_flags.set(BAR_SHHOLY);
    }

    if (player_ptr->tim_eyeeye) {
        bar_flags.set(BAR_EYEEYE);
    }

    if (player_ptr->tim_res_lite) {
        bar_flags.set(BAR_RESLITE);
    }

    if (player_ptr->tim_res_dark) {
        bar_flags.set(BAR_RESDARK);
    }

    if (player_ptr->tim_res_fear) {
        bar_flags.set(BAR_RESFEAR);
    }

    if (player_ptr->tim_emission) {
        bar_flags.set(BAR_EMISSION);
    }

    if (player_ptr->tim_exorcism) {
        bar_flags.set(BAR_EXORCISM);
    }

    if (player_ptr->tim_imm_dark) {
        bar_flags.set(BAR_IMMDARK);
    }

    const auto has_night_sight = player_ptr->tim_night_sight != 0;
    const auto has_horror_resistance = player_ptr->tim_res_horror != 0;
    const auto has_dark_aura = player_ptr->tim_sh_dark != 0;
    const auto has_reaper_hand = player_ptr->tim_reaper_hand != 0;
    bar_flags |= DeathRealmStatusBar::collect_flags(has_night_sight, has_horror_resistance, has_dark_aura, has_reaper_hand);
    add_hex_status_flags(player_ptr, bar_flags);
    return bar_flags;
}

/*!
 * @brief 下部に状態表示を行う / Show status bar
 */
void print_status(PlayerType *player_ptr)
{
    const auto &[wid, hgt] = term_get_size();
    const auto row_statbar = hgt + ROW_STATBAR;
    const auto max_col_statbar = wid + MAX_COL_STATBAR;
    term_erase(0, row_statbar, max_col_statbar);
    const auto bar_flags = collect_status_bar_flags(player_ptr);
    TERM_LEN col = 0, num = 0;
    for (int i = 0; stat_bars[i].sstr; i++) {
        if (bar_flags.test(i)) {
            col += str_display_width(stat_bars[i].lstr) + 1;
            num++;
        }
    }

    int space = 2;
    if (col - 1 > max_col_statbar) {
        space = 0;
        col = 0;

        for (int i = 0; stat_bars[i].sstr; i++) {
            if (bar_flags.test(i)) {
                col += str_display_width(stat_bars[i].sstr);
            }
        }

        if (col - 1 <= max_col_statbar - (num - 1)) {
            space = 1;
            col += num - 1;
        }
    }

    col = (max_col_statbar - col) / 2;
    for (int i = 0; stat_bars[i].sstr; i++) {
        if (!bar_flags.test(i)) {
            continue;
        }

        concptr str;
        if (space == 2) {
            str = stat_bars[i].lstr;
        } else {
            str = stat_bars[i].sstr;
        }

        c_put_str(stat_bars[i].attr, str, row_statbar, col);
        col += str_display_width(str);
        if (space > 0) {
            col++;
        }

        if (col > max_col_statbar) {
            break;
        }
    }
}

/*!
 * @brief プレイヤーのステータスを一括表示する（下部分） / Display extra info (mostly below map)
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_frame_extra(PlayerType *player_ptr)
{
    print_cut(player_ptr);
    print_stun(player_ptr);
    print_hunger(player_ptr);
    print_state(player_ptr);
    print_speed(player_ptr);
    print_study(player_ptr);
    print_imitation(player_ptr);
    print_status(player_ptr);
}
