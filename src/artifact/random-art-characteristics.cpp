/*!
 * @file random-art-characteristics.cpp
 * @brief ランダムアーティファクトのバイアス付加処理実装
 */

#include "artifact/random-art-characteristics.h"
#include "artifact/random-art-bias-types.h"
#include "flavor/object-flavor.h"
#include "game-option/cheat-types.h"
#include "io/files-util.h"
#include "object-enchant/tr-types.h"
#include "object-enchant/trc-types.h"
#include "player-base/player-class.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "util/bit-flags-calculator.h"
#include "wizard/wizard-messages.h"
#include <sstream>
#include <string_view>

static void pval_subtraction(ItemEntity *o_ptr)
{
    if (o_ptr->pval > 0) {
        o_ptr->pval = 0 - (o_ptr->pval + randint1(4));
    }

    if (o_ptr->to_a > 0) {
        o_ptr->to_a = 0 - (o_ptr->to_a + randint1(4));
    }

    if (o_ptr->to_h > 0) {
        o_ptr->to_h = 0 - (o_ptr->to_h + randint1(4));
    }

    if (o_ptr->to_d > 0) {
        o_ptr->to_d = 0 - (o_ptr->to_d + randint1(4));
    }
}

static void add_negative_flags(ItemEntity *o_ptr)
{
    if (one_in_(4)) {
        o_ptr->curse_flags.set(CurseTraitType::PERMA_CURSE);
    }

    if (one_in_(3)) {
        o_ptr->art_flags.set(TR_TY_CURSE);
    }

    if (one_in_(2)) {
        o_ptr->art_flags.set(TR_AGGRAVATE);
    }

    if (one_in_(3)) {
        o_ptr->art_flags.set(TR_DRAIN_EXP);
    }

    if (one_in_(6)) {
        o_ptr->art_flags.set(TR_ADD_L_CURSE);
    }

    if (one_in_(9)) {
        o_ptr->art_flags.set(TR_ADD_H_CURSE);
    }

    if (one_in_(9)) {
        o_ptr->art_flags.set(TR_DRAIN_HP);
    }

    if (one_in_(9)) {
        o_ptr->art_flags.set(TR_DRAIN_MANA);
    }

    if (one_in_(2)) {
        o_ptr->art_flags.set(TR_TELEPORT);
    } else if (one_in_(3)) {
        o_ptr->art_flags.set(TR_NO_TELE);
    }
}

/*!
 * @brief ランダムアーティファクトの生成中に付いた祝福を、どちらの神の祝福にするか決め直す
 * @param item 生成中のランダムアーティファクト
 * @param creator_blessing 作り手がプリーストのとき、その神の祝福 (TR_BLESSED か TR_BLESSED_EVIL)。それ以外は tl::nullopt
 * @details 生成の途中で付く祝福は、善の神の祝福 (TR_BLESSED) である。祝福が付いていなければ何もしない。
 * - 作り手がプリーストなら、作り手の神の祝福にする (作った武器を自分で使えるようにする)。
 * - そうでなく、スレイ善か *善* を持つか、偏りが「死霊」なら、邪の神の祝福にする。
 * - それ以外は、善の神の祝福のままにする。
 * 両方の神の祝福を持つ武器は作らない。乱数は引かない。
 */
void decide_random_artifact_blessing(ItemEntity &item, const tl::optional<tr_type> &creator_blessing)
{
    if (item.art_flags.has_not(TR_BLESSED) && item.art_flags.has_not(TR_BLESSED_EVIL)) {
        return;
    }

    auto blessing = TR_BLESSED;
    if (creator_blessing) {
        blessing = *creator_blessing;
    } else if (item.art_flags.has(TR_SLAY_GOOD) || item.art_flags.has(TR_KILL_GOOD) || (item.artifact_bias == RandomArtifactBias::NECROMANTIC)) {
        blessing = TR_BLESSED_EVIL;
    }

    item.art_flags.reset(TR_BLESSED);
    item.art_flags.reset(TR_BLESSED_EVIL);
    item.art_flags.set(blessing);
}

/*!
 * @brief ランダムアーティファクト生成中、対象のオブジェクトを呪いのアーティファクトにする経過処理。/ generation process of cursed artifact.
 * @details pval、AC、命中、ダメージが正の場合、符号反転の上1d4だけ悪化させ、重い呪い、呪いフラグを必ず付加。
 * 祝福を無効。確率に応じて、永遠の呪い、太古の怨念、経験値吸収、弱い呪いの継続的付加、強い呪いの継続的付加、HP吸収の呪い、
 * MP吸収の呪い、乱テレポート、反テレポート、反魔法をつける。
 * @attention プレイヤーの職業依存処理あり。
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param o_ptr 対象のオブジェクト構造体ポインタ
 */
void curse_artifact(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    pval_subtraction(o_ptr);
    o_ptr->curse_flags.set({ CurseTraitType::HEAVY_CURSE, CurseTraitType::CURSED });
    o_ptr->art_flags.reset(TR_BLESSED);
    o_ptr->art_flags.reset(TR_BLESSED_EVIL);
    add_negative_flags(o_ptr);
    if (!PlayerClass(player_ptr).is_soldier() && one_in_(3)) {
        o_ptr->art_flags.set(TR_NO_MAGIC);
    }
}

/*!
 * @brief ランダムアーティファクトの名前リストをオブジェクト種別と生成パワーに応じて選択する
 * @param armour 防具かどうか
 * @param power 生成パワー
 * @return ファイル名
 */
static std::string get_random_art_filename(const bool armour, const int power)
{
    std::stringstream ss;
    ss << (armour ? "a_" : "w_");
    switch (power) {
    case 0:
        ss << "cursed";
        break;
    case 1:
        ss << "low";
        break;
    case 2:
        ss << "med";
        break;
    default:
        ss << "high";
    }

    ss << _("_j.txt", ".txt");
    return ss.str();
}

/*!
 * @brief ランダムアーティファクト生成中、対象のオブジェクトに名前を与える.
 * @param o_ptr 処理中のアイテム参照ポインタ
 * @param armour 対象のオブジェクトが防具が否か
 * @param power 銘の基準となるオブジェクトの価値レベル(0=呪い、1=低位、2=中位、3以上=高位)
 * @return ランダムアーティファクト名
 * @details 確率によって、シンダリン銘、漢字銘 (anameからランダム)、固定名のいずれか一つが与えられる.
 * シンダリン銘：10%、漢字銘18%、固定銘72% (固定銘が尽きていたら漢字銘になることもある).
 */
std::string get_random_name(const ItemEntity &item, bool armour, int power)
{
    const auto prob = randint1(100);
    constexpr auto chance_sindarin = 10;
    if (prob <= chance_sindarin) {
        return get_table_sindarin();
    }

    constexpr auto chance_table = 20;
    if (prob <= chance_table) {
        return get_table_name();
    }

    const auto filename = get_random_art_filename(armour, power);
    const auto random_artifact_name = get_random_line(filename.data(), enum2i(item.artifact_bias));
#ifdef JP
    if (random_artifact_name) {
        return *random_artifact_name;
    }

    return get_table_name();
#else
    return *random_artifact_name;
#endif
}

/*対邪平均ダメージの計算処理*/
static int calc_arm_avgdamage(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    const auto flags = o_ptr->get_flags();
    int base, forced, vorpal;
    int s_evil = forced = vorpal = 0;
    /// @todo 最初に小数点以下を切り捨てているため誤差が大きくなっている。なるべく正しいダメージが計算されるようにしたい。
    auto dam = base = o_ptr->damage_dice.floored_expected_value();
    if (flags.has(TR_KILL_EVIL)) {
        dam = s_evil = dam * 7 / 2;
    } else if (flags.has_not(TR_KILL_EVIL) && flags.has(TR_SLAY_EVIL)) {
        dam = s_evil = dam * 2;
    } else {
        s_evil = dam;
    }

    if (flags.has(TR_FORCE_WEAPON)) {
        dam = forced = dam * 3 / 2 + o_ptr->damage_dice.floored_expected_value_multiplied_by(2);
    } else {
        forced = dam;
    }

    if (flags.has(TR_VORPAL)) {
        dam = vorpal = dam * 11 / 9;
    } else {
        vorpal = dam;
    }

    dam = dam + o_ptr->to_d;
    constexpr auto fmt = _("素:{}> 対邪:{}> 理力:{}> 切:{}> 最終:{}", "Normal:{}> Evil:{}> Force:{}> Vorpal:{}> Total:{}");
    msg_print_wizard(*player_ptr->current_floor_ptr, CHEAT_OBJECT, fmt, base, s_evil, forced, vorpal, dam);
    return dam;
}

bool has_extreme_damage_rate(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    const auto flags = o_ptr->get_flags();
    if (flags.has(TR_VAMPIRIC)) {
        if (flags.has(TR_BLOWS) && (o_ptr->pval == 1) && (calc_arm_avgdamage(player_ptr, o_ptr) > 52)) {
            return true;
        }

        if (flags.has(TR_BLOWS) && (o_ptr->pval == 2) && (calc_arm_avgdamage(player_ptr, o_ptr) > 43)) {
            return true;
        }

        if (flags.has(TR_BLOWS) && (o_ptr->pval == 3) && (calc_arm_avgdamage(player_ptr, o_ptr) > 33)) {
            return true;
        }

        if (calc_arm_avgdamage(player_ptr, o_ptr) > 63) {
            return true;
        }

        return false;
    }

    if (flags.has(TR_BLOWS) && (o_ptr->pval == 1) && (calc_arm_avgdamage(player_ptr, o_ptr) > 65)) {
        return true;
    }

    if (flags.has(TR_BLOWS) && (o_ptr->pval == 2) && (calc_arm_avgdamage(player_ptr, o_ptr) > 52)) {
        return true;
    }

    if (flags.has(TR_BLOWS) && (o_ptr->pval == 3) && (calc_arm_avgdamage(player_ptr, o_ptr) > 40)) {
        return true;
    }

    if (calc_arm_avgdamage(player_ptr, o_ptr) > 75) {
        return true;
    }

    return false;
}
