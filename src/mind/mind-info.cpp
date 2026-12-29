/*!
 * @file mind-info.cpp
 * @brief 特殊能力の成功率と効果の欄の計算
 */

#include "mind/mind-info.h"
#include "cmd-action/cmd-spell.h"
#include "inventory/inventory-slot-types.h"
#include "locale/japanese.h"
#include "mind/mind-explanations-table.h"
#include "mind/mind-force-trainer.h"
#include "mind/mind-types.h"
#include "player-info/class-info.h"
#include "player-info/equipment-info.h"
#include "player/player-status-table.h"
#include "system/player-type-definition.h"
#include "system/player/player-level.h"
#include "timed-effect/timed-effects.h"
#include "util/enum-converter.h"
#include <fmt/format.h>

/*!
 * @brief 超能力者の効果の説明を返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param power 能力の番号
 * @return 効果の説明。該当が無ければ空文字
 */
static std::string switch_mind_mindcrafter(PlayerType *player_ptr, const int power)
{
    auto &pl = PlayerLevel::get_instance();
    const auto player_level = pl.current();
    switch (power) {
    case 1:
        return fmt::format(" {}{}d{}", KWD_DAM, 3 + ((player_level - 1) / 4), 3 + player_level / 15);
    case 2:
        return fmt::format(" {}10", KWD_SPHERE);
    case 3:
        return fmt::format(" {}{}", KWD_SPHERE, player_level * 5);
    case 5:
        return fmt::format(" {}{}d8", KWD_DAM, 8 + ((player_level - 5) / 4));
    case 6:
        return fmt::format(" {}{}", KWD_DURATION, player_level);
    case 8:
        if (player_level < 25) {
            return fmt::format(" {}{}", KWD_DAM, player_level * 3 / 2);
        }

        return fmt::format(" {}d{}", KWD_DAM, player_level * ((player_level - 5) / 10 + 1));
    case 9:
        return fmt::format(" {}10+d{}", KWD_DURATION, player_level * 3 / 2);
#ifdef JP
    case 10:
        return fmt::format(" 最大重量:{}.{}kg", lb_to_kg_integer(player_level * 15), lb_to_kg_fraction(player_level * 15));
#else
    case 10:
        return fmt::format(" max wgt {}", player_level * 15);
#endif
    case 11:
        return fmt::format(" {}{}d6", KWD_DAM, player_level / 2);
    case 12:
        return fmt::format(" {}d{}+{}", KWD_DAM, player_level * 3, player_level * 3);
    case 13:
        return fmt::format(_(" 行動:{}回", " {} acts."), (player_ptr->csp + 100 - player_ptr->energy_need - 50) / 100);
    default:
        return std::string();
    }
}

/*!
 * @brief 練気術師の効果の説明を返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param power 能力の番号
 * @return 効果の説明。該当が無ければ空文字
 */
static std::string switch_mind_ki(PlayerType *player_ptr, const int power)
{
    auto &pl = PlayerLevel::get_instance();
    const auto player_level = pl.current();
    int boost = get_current_ki(player_ptr);
    if (heavy_armor(player_ptr)) {
        boost /= 2;
    }

    switch (power) {
    case 0:
        return fmt::format(" {}{}d4", KWD_DAM, 3 + ((player_level - 1) / 5) + boost / 12);
    case 2:
        return fmt::format(" {}{}+d30", KWD_DURATION, 30 + boost / 5);
    case 3:
        return fmt::format(" {}{}d5", KWD_DAM, 5 + ((player_level - 1) / 5) + boost / 10);
    case 4:
        return fmt::format(" {}{}+d20", KWD_DURATION, 20 + boost / 5);
    case 6:
        return fmt::format(" {}{}+d{}", KWD_DURATION, 15 + boost / 7, player_level / 2);
    case 7:
        return fmt::format(" {}{}d8", KWD_DAM, 8 + ((player_level - 5) / 4) + boost / 12);
    case 8:
        return fmt::format(" {}10d6+{}", KWD_DAM, player_level * 3 / 2 + boost * 3 / 5);
    case 10:
        return fmt::format(_(" 最大{}体", " max {}"), 1 + boost / 100);
    case 11:
        return fmt::format(" {}{}", KWD_DAM, 100 + player_level + boost);
    case 12:
        return fmt::format(" {}{}d15", KWD_DAM, 10 + player_level / 2 + boost * 3 / 10);
    case 13:
        return fmt::format(_(" 行動:{}+d16回", " {}+d16 acts"), 16 + boost / 20);
    default:
        return std::string();
    }
}

/*!
 * @brief 鏡使いの効果の説明を返す
 * @param power 能力の番号
 * @return 効果の説明。該当が無ければ空文字
 */
static std::string switch_mind_mirror_master(const int power)
{
    auto &pl = PlayerLevel::get_instance();
    const auto player_level = pl.current();
    switch (power) {
    case 2:
        return fmt::format(" {}{}d4", KWD_DAM, 3 + ((player_level - 1) / 5));
    case 3:
        return fmt::format(" {}10", KWD_SPHERE);
    case 5:
        return fmt::format(" {}{}", KWD_SPHERE, player_level * 5);
    case 6:
        return fmt::format(" {}20+d20", KWD_DURATION);
    case 8:
        return fmt::format(" {}{}d8", KWD_DAM, 8 + ((player_level - 5) / 4));
    case 10:
        return fmt::format(" {}{}d8", KWD_DAM, 11 + (player_level - 5) / 4);
    case 12:
        return fmt::format(" {}20+d20", KWD_DURATION);
    case 13:
        return fmt::format(" {}150+d{}", KWD_DAM, player_level * 2);
    case 16:
        return fmt::format(" {}{}", KWD_SPHERE, player_level / 2 + 10);
    case 18:
        return fmt::format(" {}6+d6", KWD_DURATION);
    case 19:
        return fmt::format(" {}{}", KWD_DAM, player_level * 11 + 5);
    case 20:
        return fmt::format(" {}4+d4", KWD_DURATION);
    default:
        return std::string();
    }
}

/*!
 * @brief 忍者の効果の説明を返す
 * @param power 能力の番号
 * @return 効果の説明。該当が無ければ空文字
 */
static std::string switch_mind_ninja(const int power)
{
    auto &pl = PlayerLevel::get_instance();
    const auto player_level = pl.current();
    switch (power) {
    case 2:
        return fmt::format(" {}10", KWD_SPHERE);
    case 4:
        return fmt::format(" {}{}", KWD_SPHERE, player_level * 5);
    case 5:
        return fmt::format(" {}30", KWD_SPHERE);
    case 8:
        return fmt::format(" {}20+d20", KWD_DURATION);
    case 9:
        return fmt::format(" {}{}", KWD_DAM, (50 + player_level) / 2);
    case 16:
        return fmt::format(" {}{}+d{}", KWD_DURATION, player_level / 2, player_level / 2);
    case 17:
        return fmt::format(" {}{}*3", KWD_DAM, (75 + player_level * 2 / 3) / 2);
    case 18:
        return fmt::format(" {}{}d10", KWD_DAM, 6 + player_level / 8);
    case 19:
        return fmt::format(" {}6+d6", KWD_DURATION);
    default:
        return std::string();
    }
}

/*!
 * @brief 特殊技能の効果情報をまとめたフォーマットを返す
 * @param use_mind 職業毎の特殊技能ID
 * @param power モンスター魔法のID
 * @return std::string 特殊技能の情報を表す文字列
 */
std::string mindcraft_info(PlayerType *player_ptr, MindKindType use_mind, int power)
{
    switch (use_mind) {
    case MindKindType::MINDCRAFTER:
        return switch_mind_mindcrafter(player_ptr, power);
    case MindKindType::KI:
        return switch_mind_ki(player_ptr, power);
    case MindKindType::MIRROR_MASTER:
        return switch_mind_mirror_master(power);
    case MindKindType::NINJUTSU:
        return switch_mind_ninja(power);
    default:
        return std::string();
    }
}

/*!
 * @brief 特殊技能の失敗率と消費量を計算する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param use_mind 特殊技能の種類
 * @param index 特殊技能の番号
 * @return 失敗率と消費量
 * @details 技能を選ぶ一覧、実際の成否の判定、サブウィンドウの一覧で共用し、値をそろえる。
 */
MindPowerChance calc_mind_power_chance(PlayerType *player_ptr, MindKindType use_mind, int index)
{
    const auto &spell = mind_powers[enum2i(use_mind)].info[index];
    PERCENTAGE chance = spell.fail;
    auto mana_cost = spell.mana_cost;
    if (chance == 0) {
        return { chance, mana_cost };
    }

    chance -= 3 * (PlayerLevel::get_instance().current() - spell.min_lev);
    chance -= 3 * (adj_mag_stat[player_ptr->stat_index[mp_ptr->spell_stat]] - 1);
    // 練気術師は重い鎧と扱いにくい武器で失敗率が上がり (最低失敗率の切り上げの前後の両方で足す)、
    // ほかの武器でも少し上がる。練気は溜めた気の量で消費が増える
    auto ki_penalty_count = 0;
    if (use_mind == MindKindType::KI) {
        ki_penalty_count = (heavy_armor(player_ptr) ? 1 : 0) + (player_ptr->is_icky_wield[0] ? 1 : 0) + (player_ptr->is_icky_wield[1] ? 1 : 0);
        chance += 20 * ki_penalty_count;
        if (!player_ptr->is_icky_wield[0] && has_melee_weapon(player_ptr, INVEN_MAIN_HAND)) {
            chance += 10;
        }

        if (!player_ptr->is_icky_wield[1] && has_melee_weapon(player_ptr, INVEN_SUB_HAND)) {
            chance += 10;
        }

        if (index == 5) {
            for (auto j = 0; j < get_current_ki(player_ptr) / 50; j++) {
                mana_cost += (j + 1) * 3 / 2;
            }
        }
    }

    if ((use_mind != MindKindType::BERSERKER) && (use_mind != MindKindType::NINJUTSU) && (use_mind != MindKindType::DANCER) && (mana_cost > player_ptr->csp)) {
        chance += 5 * (mana_cost - player_ptr->csp);
    }

    chance += player_ptr->to_m_chance;
    const PERCENTAGE minfail = adj_mag_fail[player_ptr->stat_index[mp_ptr->spell_stat]];
    if (chance < minfail) {
        chance = minfail;
    }

    chance += player_ptr->effects()->stun().get_magic_chance_penalty();
    chance += 5 * ki_penalty_count;
    if (chance > 95) {
        chance = 95;
    }

    return { chance, mana_cost };
}

/*!
 * @brief 特殊技能の一覧の消費の欄の見出しを返す
 * @param use_mind 特殊技能の種類
 * @return 見出し (HP・MP・拍)
 */
std::string_view MindCostLabel::get(MindKindType use_mind)
{
    switch (use_mind) {
    case MindKindType::BERSERKER:
    case MindKindType::NINJUTSU:
        return "HP";
    case MindKindType::DANCER:
        return _("拍", "Bt");
    default:
        return "MP";
    }
}
