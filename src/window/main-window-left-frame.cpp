/*!
 * @file main-window-left-frame.cpp
 * @brief メインウィンドウ左側のステータスを表示する
 */

#include "window/main-window-left-frame.h"
#include "floor/dungeon-feeling.h"
#include "game-option/special-options.h"
#include "game-option/text-display-options.h"
#include "locale/multibyte-char.h"
#include "mind/snatcher.h"
#include "player-base/player-race.h"
#include "player-info/class-info.h"
#include "player-info/mimic-info-table.h"
#include "player/player-status-table.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/z-term.h"
#include "timed-effect/timed-effects.h"
#include "tracking/health-bar-tracker.h"
#include "window/main-window-row-column.h"
#include "window/main-window-stat-poster.h"
#include "window/main-window-util.h"
#include "world/world.h"
#include <fmt/format.h>

/*!
 * @brief ターゲットしているモンスターの情報部に表示する状態異常と文字色の対応を保持する構造体
 */
struct condition_layout_info {
    std::string label;
    TERM_COLOR color;
};

/*!
 * @brief プレイヤーの称号を表示する / Prints "title", including "wizard" or "winner" as needed.
 */
void print_title(PlayerType *player_ptr)
{
    // 憑依術師の身体名のように長い称号は、称号欄の幅 (12桁) に収める
    print_field(str_prefix_by_width(get_player_title(player_ptr), 12), ROW_TITLE, COL_TITLE);
}

/*!
 * @brief 画面左の称号欄に表示する文字列を返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 称号 (ウィザード・勝利者の表示を含む)
 */
std::string get_player_title(PlayerType *player_ptr)
{
    const auto &world = AngbandWorld::get_instance();
    if (world.wizard) {
        return _("[ウィザード]", "[=-WIZARD-=]");
    }

    if (world.total_winner) {
        if (world.is_player_true_winner()) {
            return _("*真・勝利者*", "*TRUEWINNER*");
        }

        return _("***勝利者***", "***WINNER***");
    }

    // 憑依術師は憑依している身体のモンスター名が称号になる
    if (Snatcher(player_ptr).is_snatcher()) {
        return Snatcher(player_ptr).get_title();
    }

    return player_titles.at(player_ptr->pclass).at((player_ptr->lev - 1) / 5);
}

/*!
 * @brief 画面左の種族欄に表示する種族名を返す (変身中は変身先の名前)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 種族名 (画面では先頭12桁だけが表示される)
 */
std::string get_displayed_race_title(PlayerType *player_ptr)
{
    const auto &title = player_ptr->mimic_form == MimicKindType::NONE ? rp_ptr->title : mimic_info.at(player_ptr->mimic_form).title;
    return title.string();
}

/*!
 * @brief プレイヤーのレベルを表示する / Prints level
 */
void print_level(PlayerType *player_ptr)
{
    const auto tmp = fmt::format("{:5}", player_ptr->lev);
    if (player_ptr->lev >= player_ptr->max_plv) {
        put_str(_("レベル ", "LEVEL "), ROW_LEVEL, 0);
        c_put_str(TERM_L_GREEN, tmp, ROW_LEVEL, COL_LEVEL + 7);
    } else {
        put_str(_("xレベル", "Level "), ROW_LEVEL, 0);
        c_put_str(TERM_YELLOW, tmp, ROW_LEVEL, COL_LEVEL + 7);
    }
}

/*!
 * @brief プレイヤーの経験値を表示する / Display the experience
 */
void print_exp(PlayerType *player_ptr)
{
    std::string out_val;

    PlayerRace pr(player_ptr);
    if ((!exp_need) || pr.equals(PlayerRaceType::ANDROID)) {
        // 憑依術師は現在の身体のレベル上限に達すると、経験値の代わりに ******** を表示する
        out_val = Snatcher(player_ptr).is_level_capped() ? "********" : fmt::format("{:8}", player_ptr->exp);
    } else {
        if ((player_ptr->lev >= PY_MAX_LEVEL) || Snatcher(player_ptr).is_level_capped()) {
            out_val = "********";
        } else {
            out_val = fmt::format("{:8}", calc_next_level_exp(player_ptr->lev, player_ptr->expfact, false) - player_ptr->exp);
        }
    }

    if (player_ptr->exp >= player_ptr->max_exp) {
        if (pr.equals(PlayerRaceType::ANDROID)) {
            put_str(_("強化 ", "Cst "), ROW_EXP, 0);
        } else {
            put_str(_("経験 ", "EXP "), ROW_EXP, 0);
        }
        c_put_str(TERM_L_GREEN, out_val, ROW_EXP, COL_EXP + 4);
    } else {
        put_str(_("x経験", "Exp "), ROW_EXP, 0);
        c_put_str(TERM_YELLOW, out_val, ROW_EXP, COL_EXP + 4);
    }
}

/*!
 * @brief プレイヤーのACを表示する / Prints current AC
 */
void print_ac(PlayerType *player_ptr)
{
    /* AC の表示方式を変更している */
    put_str(_(" ＡＣ(     )", "Cur AC "), ROW_AC, COL_AC);
    c_put_str(TERM_L_GREEN, fmt::format("{:5}", player_ptr->dis_ac + player_ptr->dis_to_a), ROW_AC, COL_AC + _(6, 7));
}

/*!
 * @brief プレイヤーのHPを表示する / Prints Cur/Max hit points
 */
void print_hp(PlayerType *player_ptr)
{
    put_str("HP", ROW_CURHP, COL_CURHP);
    TERM_COLOR color;
    if (player_ptr->chp >= player_ptr->mhp) {
        color = TERM_L_GREEN;
    } else if (player_ptr->chp > (player_ptr->mhp * hitpoint_warn) / 10) {
        color = TERM_YELLOW;
    } else {
        color = TERM_RED;
    }

    c_put_str(color, fmt::format("{:4}", player_ptr->chp), ROW_CURHP, COL_CURHP + 3);
    put_str("/", ROW_CURHP, COL_CURHP + 7);
    color = TERM_L_GREEN;
    c_put_str(color, fmt::format("{:4}", player_ptr->mhp), ROW_CURHP, COL_CURHP + 8);
}

/*!
 * @brief プレイヤーのMPを表示する / Prints players max/cur spell points
 */
void print_sp(PlayerType *player_ptr)
{
    if (!mp_ptr->spell_first) {
        return;
    }

    // 憑依術師は、魔法を使えない身体ではMPを表示しない (憑依前の表示は消す)
    if (Snatcher(player_ptr).is_snatcher() && !Snatcher(player_ptr).get_body().has_spells()) {
        term_erase(COL_CURSP, ROW_CURSP, 12);
        return;
    }

    put_str(_("MP", "SP"), ROW_CURSP, COL_CURSP);
    byte color;
    if (player_ptr->csp >= player_ptr->msp) {
        color = TERM_L_GREEN;
    } else if (player_ptr->csp > (player_ptr->msp * mana_warn) / 10) {
        color = TERM_YELLOW;
    } else {
        color = TERM_RED;
    }

    c_put_str(color, fmt::format("{:4}", player_ptr->csp), ROW_CURSP, COL_CURSP + 3);
    put_str("/", ROW_CURSP, COL_CURSP + 7);
    color = TERM_L_GREEN;
    c_put_str(color, fmt::format("{:4}", player_ptr->msp), ROW_CURSP, COL_CURSP + 8);
}

/*!
 * @brief プレイヤーの所持金を表示する / Prints current gold
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_gold(PlayerType *player_ptr)
{
    put_str(_("＄ ", "AU "), ROW_GOLD, COL_GOLD);
    c_put_str(TERM_L_GREEN, fmt::format("{:9}", player_ptr->au), ROW_GOLD, COL_GOLD + 3);
}

/*!
 * @brief 現在のフロアの深さを表示する / Prints depth in stat area
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_depth(PlayerType *player_ptr)
{
    TERM_COLOR attr = TERM_WHITE;
    const auto &[wid, hgt] = term_get_size();
    const auto col_depth = wid + COL_DEPTH;
    const auto row_depth = hgt + ROW_DEPTH;
    const auto &floor = *player_ptr->current_floor_ptr;
    if (!floor.is_underground()) {
        c_prt(attr, fmt::format("{:>7}", _("地上", "Surf.")), row_depth, col_depth);
        return;
    }

    std::string depths;
    if (depth_in_feet) {
        depths = fmt::format(_("{} ft", "{} ft"), floor.dun_level * 50);
    } else {
        depths = fmt::format(_("{} 階", "Lev {}"), floor.dun_level);
    }

    switch (DungeonFeeling::get_instance().get_feeling()) {
    case 0:
        attr = TERM_SLATE;
        break; /* Unknown */
    case 1:
        attr = TERM_L_BLUE;
        break; /* Special */
    case 2:
        attr = TERM_VIOLET;
        break; /* Horrible visions */
    case 3:
        attr = TERM_RED;
        break; /* Very dangerous */
    case 4:
        attr = TERM_L_RED;
        break; /* Very bad feeling */
    case 5:
        attr = TERM_ORANGE;
        break; /* Bad feeling */
    case 6:
        attr = TERM_YELLOW;
        break; /* Nervous */
    case 7:
        attr = TERM_L_UMBER;
        break; /* Luck is turning */
    case 8:
        attr = TERM_L_WHITE;
        break; /* Don't like */
    case 9:
        attr = TERM_WHITE;
        break; /* Reasonably safe */
    case 10:
        attr = TERM_WHITE;
        break; /* Boring place */
    }

    c_prt(attr, fmt::format("{:>7}", depths), row_depth, col_depth);
}

/*!
 * @brief プレイヤーのステータスを一括表示する（左側部分） / Display basic info (mostly left of map)
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void print_frame_basic(PlayerType *player_ptr)
{
    print_field(str_prefix_by_width(get_displayed_race_title(player_ptr), 12), ROW_RACE, COL_RACE);
    print_title(player_ptr);
    print_level(player_ptr);
    print_exp(player_ptr);
    for (int i = 0; i < A_MAX; i++) {
        print_stat(player_ptr, i);
    }

    print_ac(player_ptr);
    print_hp(player_ptr);
    print_sp(player_ptr);
    print_gold(player_ptr);
    print_depth(player_ptr);
    print_health(player_ptr, true);
    print_health(player_ptr, false);
}

/*!
 * @brief wizardモード中の闘技場情報を表示する
 * @param player_ptr プレイヤーへの参照ポインタ
 */
static void print_health_monster_in_arena_for_wizard(PlayerType *player_ptr)
{
    int row = ROW_INFO - 1;
    int col = COL_INFO + 2;

    const int max_num_of_monster_in_arena = 4;

    auto &monrace_configs = MonraceConfigs::get_instance();
    for (int i = 0; i < max_num_of_monster_in_arena; i++) {
        auto row_offset = i;
        auto monster_list_index = i + 1; // m_listの1-4に闘技場のモンスターデータが入っている

        term_putstr(col - 2, row + row_offset, 12, TERM_WHITE, "      /     ");

        auto &monster = player_ptr->current_floor_ptr->m_list[monster_list_index];
        if (monster.is_valid()) {
            const auto &monrace = monster.get_monrace();
            const auto symbol_config = monrace_configs.get_symbol(monrace.idx);
            term_putstr(col - 2, row + row_offset, 2, symbol_config.color, fmt::format("{:c}", symbol_config.character));
            term_putstr(col - 1, row + row_offset, 5, TERM_WHITE, fmt::format("{:5}", monster.hp));
            term_putstr(col + 5, row + row_offset, 6, TERM_WHITE, fmt::format("{:5}", monster.max_maxhp));
        }
    }
}

/*!
 * @brief 対象のモンスターからcondition_layout_infoのリストを生成して返す
 * @param monster 対象のモンスター
 * @return condition_layout_infoのリスト
 */
static std::vector<condition_layout_info> get_condition_layout_info(const MonsterEntity &monster)
{
    std::vector<condition_layout_info> result;

    if (monster.has_timed_effect(MonsterTimedEffect::INVULNERABILITY)) {
        result.push_back({ effect_type_to_label.at(MonsterTimedEffect::INVULNERABILITY), TERM_WHITE });
    }
    if (monster.has_timed_effect(MonsterTimedEffect::FAST)) {
        result.push_back({ effect_type_to_label.at(MonsterTimedEffect::FAST), TERM_L_GREEN });
    }
    if (monster.has_timed_effect(MonsterTimedEffect::SLOW)) {
        result.push_back({ effect_type_to_label.at(MonsterTimedEffect::SLOW), TERM_UMBER });
    }
    if (monster.has_timed_effect(MonsterTimedEffect::FEAR)) {
        result.push_back({ effect_type_to_label.at(MonsterTimedEffect::FEAR), TERM_SLATE });
    }
    if (monster.has_timed_effect(MonsterTimedEffect::CONFUSION)) {
        result.push_back({ effect_type_to_label.at(MonsterTimedEffect::CONFUSION), TERM_L_UMBER });
    }
    if (monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
        result.push_back({ effect_type_to_label.at(MonsterTimedEffect::SLEEP), TERM_BLUE });
    }
    if (monster.has_timed_effect(MonsterTimedEffect::STUN)) {
        result.push_back({ effect_type_to_label.at(MonsterTimedEffect::STUN), TERM_ORANGE });
    }

    return result;
}

/*!
 * @brief モンスターの体力ゲージを表示する
 * @param riding TRUEならば騎乗中のモンスターの体力、FALSEならターゲットモンスターの体力を表示する。表示位置は固定。
 * @details
 * <pre>
 * Redraw the "monster health bar"	-DRS-
 * Rather extensive modifications by	-BEN-
 *
 * The "monster health bar" provides visual feedback on the "health"
 * of the monster currently being "tracked".  There are several ways
 * to "track" a monster, including targetting it, attacking it, and
 * affecting it (and nobody else) with a ranged attack.
 *
 * Display the monster health bar (affectionately known as the
 * "health-o-meter").  Clear health bar if nothing is being tracked.
 * Auto-track current target monster when bored.  Note that the
 * health-bar stops tracking any monster that "disappears".
 * </pre>
 */
void print_health(PlayerType *player_ptr, bool riding)
{
    tl::optional<short> monster_idx;
    int row, col;

    if (riding) {
        if (player_ptr->riding > 0) {
            monster_idx = player_ptr->riding;
        }
        row = ROW_RIDING_INFO;
        col = COL_RIDING_INFO;
    } else {
        // ウィザードモードで闘技場観戦時の表示
        if (AngbandWorld::get_instance().wizard && AngbandSystem::get_instance().is_phase_out()) {
            print_health_monster_in_arena_for_wizard(player_ptr);
            return;
        }

        auto &tracker = HealthBarTracker::get_instance();
        if (tracker.is_tracking()) {
            monster_idx = tracker.get_trackee();
        }
        row = ROW_INFO;
        col = COL_INFO;
    }

    const auto max_width = 12; // 表示幅
    const auto &[wid, hgt] = term_get_size();
    const auto extra_line_count = riding ? 0 : hgt - MAIN_TERM_MIN_ROWS;
    for (auto y = row; y < row + extra_line_count + 1; ++y) {
        term_erase(col, y, max_width);
    }

    if (!monster_idx) {
        return;
    }

    const auto &monster = player_ptr->current_floor_ptr->m_list[*monster_idx];

    if ((!monster.ml) || (player_ptr->effects()->hallucination().is_active()) || monster.is_dead()) {
        term_putstr(col, row, max_width, TERM_WHITE, "[----------]");
        return;
    }

    const auto &[hit_point_bar_color, len] = monster.get_hp_bar_data();
    term_putstr(col, row, max_width, TERM_WHITE, "[----------]");
    term_putstr(col + 1, row, len, hit_point_bar_color, "**********");

    // 騎乗中のモンスターの状態異常は表示しない
    if (riding) {
        return;
    }

    int col_offset = 0;
    int row_offset = 1;

    // 一時的状態異常
    // MAX_WIDTHを超えたら次の行に移動する
    for (const auto &info : get_condition_layout_info(monster)) {
        if (row_offset > extra_line_count) {
            break;
        }
        if (col_offset + str_display_width(info.label) > max_width) { // 改行が必要かどうかチェック
            col_offset = 0;
            row_offset++;
        }
        term_putstr(col + col_offset, row + row_offset, max_width, info.color, info.label);
        col_offset += str_display_width(info.label) + 1; // 文字数と空白の分だけoffsetを加算
    }
}
