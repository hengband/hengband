#include "spell/spell-info.h"
#include "avatar/avatar.h"
#include "bot/bot-json-output.h"
#include "io/input-key-requester.h"
#include "player-base/player-class.h"
#include "player-info/class-info.h"
#include "player/player-realm.h"
#include "player/player-skill.h"
#include "player/player-spell-status.h"
#include "player/player-status-table.h"
#include "player/player-status.h"
#include "realm/realm-types.h"
#include "spell/spells-execution.h"
#include "status/bad-status-setter.h"
#include "status/base-status.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "timed-effect/timed-effects.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-converter.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <algorithm>
#include <cstdint>
#include <fmt/format.h>
#include <limits>
#include <string>
#include <vector>

/*!
 * @brief 呪文の消費MPを返す /
 * Modify mana consumption rate using spell exp and dec_mana
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param need_mana 基本消費MP
 * @param spell_id 呪文ID
 * @param realm 魔法領域
 * @return 消費MP
 */
MANA_POINT mod_need_mana(PlayerType *player_ptr, MANA_POINT need_mana, SPELL_IDX spell_id, RealmType realm)
{
    constexpr auto MANA_CONST = 2400;
    constexpr auto MANA_DIV = 4;
    constexpr auto DEC_MANA_DIV = 3;
    if (PlayerRealm::is_magic(realm) || PlayerRealm::is_technic(realm)) {
        need_mana = need_mana * (MANA_CONST + PlayerSkill::spell_exp_at(PlayerSkillRank::EXPERT) - PlayerSkill(player_ptr).exp_of_spell(realm, spell_id)) + (MANA_CONST - 1);
        need_mana *= player_ptr->dec_mana ? DEC_MANA_DIV : MANA_DIV;
        need_mana /= MANA_CONST * MANA_DIV;
        if (need_mana < 1) {
            need_mana = 1;
        }
    } else {
        if (player_ptr->dec_mana) {
            need_mana = (need_mana + 1) * DEC_MANA_DIV / MANA_DIV;
        }
    }

    return need_mana;
}

/*!
 * @brief MP不足の詠唱・技能で発生する状態異常の時間を抽選する
 * @param need_mana 呼び出し側が用いる消費MPまたは不足MP
 * @return 状態異常の上限10000を超えない時間
 * @details 職業魔法以外の技能と保存済みMPも入力元になるため、入力型intの範囲で乗算を保護する。
 * 現在のClassMagic上限2047と正常な保存値だけでは、この抽選上限の保護には到達しない。
 */
TIME_EFFECT roll_spell_over_exertion_duration(MANA_POINT need_mana)
{
    const auto maximum = std::clamp<int64_t>(5LL * need_mana + 1, 1, std::numeric_limits<int>::max());
    // 抽選後に上限へ丸め、shortへの変換で負の麻痺時間にならないようにする。
    return static_cast<TIME_EFFECT>(std::min(randint1(static_cast<int>(maximum)), 10000));
}

/*!
 * @brief MP が足りないまま唱えたときに、気絶して体を悪くする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param need_mana 唱えるのに必要だった MP
 * @param virtue 変化する徳
 * @param virtue_amount 徳の変化量
 * @details MP を 0 にし、MP に応じた時間だけ麻痺する。徳が変わり、1/2 の確率で耐久力が下がる (さらに 1/4 の確率で永続的に)。
 */
void process_spell_over_exertion(PlayerType *player_ptr, MANA_POINT need_mana, Virtue virtue, int virtue_amount)
{
    player_ptr->csp = 0;
    player_ptr->csp_frac = 0;
    msg_print(_("精神を集中しすぎて気を失ってしまった！", "You faint from the effort!"));
    (void)BadStatusSetter(player_ptr).mod_paralysis(roll_spell_over_exertion_duration(need_mana));
    chg_virtue(player_ptr, virtue, virtue_amount);
    if (one_in_(2)) {
        const auto perm = one_in_(4);
        msg_print(_("体を悪くしてしまった！", "You have damaged your health!"));
        (void)dec_stat(player_ptr, A_CON, 15 + randint1(10), perm);
    }
}

/*!
 * @brief 呪文の失敗率修正処理1(呪い、消費魔力減少、呪文簡易化) /
 * Modify spell fail rate
 * Using to_m_chance, dec_mana, easy_spell and heavy_spell
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param chance 修正前失敗率
 * @return 失敗率(%)
 * @todo 統合を検討
 */
PERCENTAGE mod_spell_chance_1(PlayerType *player_ptr, PERCENTAGE chance)
{
    chance += player_ptr->to_m_chance;

    if (player_ptr->hard_spell) {
        chance += 20;
    }

    if (player_ptr->dec_mana && player_ptr->easy_spell) {
        chance -= 4;
    } else if (player_ptr->easy_spell) {
        chance -= 3;
    } else if (player_ptr->dec_mana) {
        chance -= 2;
    }

    return chance;
}

/*!
 * @brief 呪文の失敗率修正処理2(消費魔力減少、呪い、負値修正) /
 * Modify spell fail rate
 * Using to_m_chance, dec_mana, easy_spell and heavy_spell
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param chance 修正前失敗率
 * @return 失敗率(%)
 * Modify spell fail rate (as "suffix" process)
 * Using dec_mana, easy_spell and heavy_spell
 * Note: variable "chance" cannot be negative.
 * @todo 統合を検討
 */
PERCENTAGE mod_spell_chance_2(PlayerType *player_ptr, PERCENTAGE chance)
{
    if (player_ptr->dec_mana) {
        chance--;
    }
    if (player_ptr->hard_spell) {
        chance += 5;
    }
    return std::max(chance, 0);
}

/*!
 * @brief 呪文の失敗率計算メインルーチン /
 * Returns spell chance of failure for spell -RAK-
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param spell_id 呪文ID
 * @param use_realm 魔法領域ID
 * @return 失敗率(%)
 */
PERCENTAGE spell_chance(PlayerType *player_ptr, SPELL_IDX spell_id, RealmType use_realm)
{
    if (mp_ptr->spell_book == ItemKindType::NONE) {
        return 100;
    }
    if (use_realm == RealmType::HISSATSU) {
        return 0;
    }

    PlayerRealm pr(player_ptr);
    const auto &spell = PlayerRealm::get_spell_info(use_realm, spell_id, pr.position_of(use_realm));
    if (!spell.is_learnable()) {
        return 100;
    }

    PERCENTAGE chance = spell.sfail;
    chance -= 3 * (PlayerLevel::get_instance().current() - spell.get_learn_level());
    chance -= 3 * (adj_mag_stat[player_ptr->stat_index[mp_ptr->spell_stat]] - 1);
    if (player_ptr->riding) {
        const auto &riding_monrace = player_ptr->current_floor_ptr->m_list[player_ptr->riding].get_monrace();
        chance += (std::max(riding_monrace.level - player_ptr->skill_exp[PlayerSkillKindType::RIDING] / 100 - 10, 0));
    }

    MANA_POINT need_mana = mod_need_mana(player_ptr, spell.smana, spell_id, use_realm);
    if (need_mana > player_ptr->csp) {
        chance += 5 * (need_mana - player_ptr->csp);
    }

    PlayerClass pc(player_ptr);
    if (!pr.realm1().equals(use_realm) && (pc.equals(PlayerClassType::MAGE) || pc.equals(PlayerClassType::PRIEST))) {
        chance += 5;
    }

    PERCENTAGE minfail = adj_mag_fail[player_ptr->stat_index[mp_ptr->spell_stat]];
    if (mp_ptr->has_magic_fail_rate_cap) {
        if (minfail < 5) {
            minfail = 5;
        }
    }

    if ((pc.equals(PlayerClassType::PRIEST) || pc.equals(PlayerClassType::SORCERER))) {
        if (player_ptr->is_icky_wield[0]) {
            chance += 25;
        }

        if (player_ptr->is_icky_wield[1]) {
            chance += 25;
        }
    }

    chance = mod_spell_chance_1(player_ptr, chance);
    PERCENTAGE penalty = (mp_ptr->spell_stat == A_WIS) ? 10 : 4;
    switch (use_realm) {
    case RealmType::NATURE:
        if ((player_ptr->alignment > 50) || (player_ptr->alignment < -50)) {
            chance += penalty;
        }
        break;
    case RealmType::LIFE:
    case RealmType::CRUSADE:
        if (player_ptr->alignment < -20) {
            chance += penalty;
        }
        break;
    case RealmType::DEATH:
    case RealmType::DAEMON:
    case RealmType::HEX:
        if (player_ptr->alignment > 20) {
            chance += penalty;
        }
        break;
    default:
        break;
    }

    if (chance < minfail) {
        chance = minfail;
    }

    chance += player_ptr->effects()->stun().get_magic_chance_penalty();
    if (chance > 95) {
        chance = 95;
    }

    if (pr.realm1().equals(use_realm) || pr.realm2().equals(use_realm) || pc.is_every_magic()) {
        auto exp = PlayerSkill(player_ptr).exp_of_spell(use_realm, spell_id);
        if (exp >= PlayerSkill::spell_exp_at(PlayerSkillRank::EXPERT)) {
            chance--;
        }
        if (exp >= PlayerSkill::spell_exp_at(PlayerSkillRank::MASTER)) {
            chance--;
        }
    }

    return mod_spell_chance_2(player_ptr, chance);
}

/*!
 * @brief 呪文情報の表示処理 /
 * Print a list of spells (for browsing or casting or viewing)
 * @param player_ptr 術者の参照ポインタ
 * @param target_spell_id 呪文ID
 * @param spell_ids 表示するスペルID配列の参照ポインタ
 * @param num 表示するスペルの数(spellsの要素数)
 * @param y 表示メッセージ左上Y座標
 * @param x 表示メッセージ左上X座標
 * @param use_realm 魔法領域ID
 * @param is_command_list 操作メニューの一覧ならtrue。サブウィンドウの再描画はスナップショットを出さない。
 */
void print_spells(PlayerType *player_ptr, SPELL_IDX target_spell_id, const SPELL_IDX *spell_ids, int num, TERM_LEN y, TERM_LEN x, RealmType use_realm, bool is_command_list)
{
    if ((!PlayerRealm::is_magic(use_realm) && !PlayerRealm::is_technic(use_realm)) && AngbandWorld::get_instance().wizard) {
        msg_print(_("警告！ print_spell が領域なしに呼ばれた", "Warning! print_spells called with null realm"));
    }

    prt("", y, x);
    char buf[256];
    if (use_realm == RealmType::HISSATSU) {
        strcpy(buf, _("  Lv   MP", "  Lv   SP"));
    } else {
        strcpy(buf, _("熟練度 Lv   MP 失率 効果", "Profic Lv   SP Fail Effect"));
    }

    put_str(_("名前", "Name"), y, x + 5);
    put_str(buf, y, x + 29);

    int increment = 64;
    PlayerClass pc(player_ptr);
    PlayerRealm pr(player_ptr);
    if (pc.is_every_magic()) {
        increment = 0;
    } else if (pr.realm1().equals(use_realm)) {
        increment = 0;
    } else if (pr.realm2().equals(use_realm)) {
        increment = 32;
    }

    int i;
    std::string ryakuji;
    bool max = false;
    std::vector<BotSpellListRow> bot_rows;
    for (i = 0; i < num; i++) {
        const auto spell_id = spell_ids[i];
        const auto &spell = PlayerRealm::get_spell_info(use_realm, spell_id, pr.position_of(use_realm));

        MANA_POINT need_mana;
        if (use_realm == RealmType::HISSATSU) {
            need_mana = spell.smana;
        } else {
            auto exp = PlayerSkill(player_ptr).exp_of_spell(use_realm, spell_id);
            need_mana = mod_need_mana(player_ptr, spell.smana, spell_id, use_realm);
            PlayerSkillRank skill_rank;
            if ((increment == 64) || !spell.is_learnable()) {
                skill_rank = PlayerSkillRank::UNSKILLED;
            } else {
                skill_rank = PlayerSkill::spell_skill_rank(exp);
            }

            max = false;
            if (!increment && (skill_rank == PlayerSkillRank::MASTER)) {
                max = true;
            } else if ((increment == 32) && (skill_rank >= PlayerSkillRank::EXPERT)) {
                max = true;
            } else if (!spell.is_learnable()) {
                max = true;
            } else if (pc.equals(PlayerClassType::RED_MAGE) && (skill_rank >= PlayerSkillRank::SKILLED)) {
                max = true;
            }

            ryakuji = PlayerSkill::skill_rank_abbrev(skill_rank);
        }

        std::string out_val;
        if (use_menu && target_spell_id) {
            if (i == (target_spell_id - 1)) {
                out_val = _("  》 ", "  >  ");
            } else {
                out_val = "     ";
            }
        } else {
            out_val = fmt::format("  {:c}) ", I2A(i));
        }

        BotSpellListRow bot_row{};
        bot_row.spell_id = spell_id;
        if (!spell.is_learnable()) {
            out_val.append(fmt::format("{:<30}", _("(判読不能)", "(illegible)")));
            c_prt(TERM_L_DARK, out_val, y + i + 1, x);
            bot_row.status = "illegible";
            bot_rows.push_back(std::move(bot_row));
            continue;
        }

        const auto info = exe_spell(player_ptr, use_realm, spell_id, SpellProcessType::INFO);
        concptr comment = info->data();
        byte line_attr = TERM_WHITE;
        bot_row.status = "available";
        PlayerSpellStatus pss(player_ptr);
        const auto realm_status = pr.realm1().equals(use_realm) ? pss.realm1() : pss.realm2();
        if (pc.is_every_magic()) {
            auto &pl = PlayerLevel::get_instance();
            if (!spell.can_learn_at(pl.max_level())) {
                comment = _("未知", "unknown");
                line_attr = TERM_L_BLUE;
                bot_row.status = "unknown";
            } else if (!spell.can_learn_at(pl.current())) {
                comment = _("忘却", "forgotten");
                line_attr = TERM_YELLOW;
                bot_row.status = "forgotten";
            }
        } else if (!pr.realm1().equals(use_realm) && !pr.realm2().equals(use_realm)) {
            comment = _("未知", "unknown");
            line_attr = TERM_L_BLUE;
            bot_row.status = "unknown";
        } else if (realm_status.is_forgotten(spell_id)) {
            comment = _("忘却", "forgotten");
            line_attr = TERM_YELLOW;
            bot_row.status = "forgotten";
        } else if (!realm_status.is_learned(spell_id)) {
            comment = _("未知", "unknown");
            line_attr = TERM_L_BLUE;
            bot_row.status = "unknown";
        } else if (!realm_status.is_worked(spell_id)) {
            comment = _("未経験", "untried");
            line_attr = TERM_L_GREEN;
            bot_row.status = "untried";
        }

        const auto &spell_name = PlayerRealm::get_spell_name(use_realm, spell_id);
        bot_row.name = spell_name;
        bot_row.level = spell.get_learn_level();
        bot_row.mana = need_mana;
        if (use_realm == RealmType::HISSATSU) {
            out_val.append(fmt::format("{:<25} {:2} {:4}", spell_name, spell.get_learn_level(), need_mana));
        } else {
            const auto chance = spell_chance(player_ptr, spell_id, use_realm);
            out_val.append(fmt::format("{:<25}{:c}{:<4} {:2} {:4} {:3}% {}", spell_name, (max ? '!' : ' '), ryakuji, spell.get_learn_level(), need_mana, chance, comment));
            bot_row.fail = chance;
            bot_row.proficiency = ryakuji;
            bot_row.proficiency_mark = max;
            bot_row.info = comment;
        }

        c_prt(line_attr, out_val, y + i + 1, x);
        bot_rows.push_back(std::move(bot_row));
    }

    prt("", y + i + 1, x);
    if (is_command_list) {
        output_bot_json_spell_list_snapshot(player_ptr, enum2i(use_realm), bot_rows);
    }
}
