/*!
 * @file mutation-attack.cpp
 * @date 2026/12/20
 * @brief プレイヤーの変異 (角・クチバシ・尻尾・象の鼻・触手) による打撃処理の実装
 */

#include "player-attack/mutation-attack.h"
#include "combat/attack-accuracy.h"
#include "combat/attack-criticality.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "monster-race/race-kind-flags.h"
#include "monster/monster-damage.h"
#include "monster/monster-describer.h"
#include "monster/monster-status-setter.h"
#include "monster/monster-status.h"
#include "mutation/mutation-flag-types.h"
#include "player/player-damage.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "util/dice.h"
#include "view/display-messages.h"
#include "wizard/wizard-messages.h"
#include <algorithm>

struct MutationAttack::Blow {
    PlayerMutationType type;
    int dice_num; //!< ダメージのダイス数
    int dice_sides; //!< ダメージのダイスの面数
    WEIGHT weight; //!< 攻撃の重さ (クリティカルの判定に使う)
    const char *desc; //!< 攻撃に使う部位の名前
};

MutationAttack::MutationAttack(PlayerType *player_ptr, MONSTER_IDX m_idx, bool fear)
    : player_ptr(player_ptr)
    , m_idx(m_idx)
    , monster(player_ptr->current_floor_ptr->m_list[m_idx])
    , fear(fear)
{
}

/*!
 * @brief 打撃に使える変異を、1つでも持っているか
 */
bool MutationAttack::is_available(PlayerType *player_ptr)
{
    return std::ranges::any_of(get_blows(), [player_ptr](const Blow &blow) { return player_ptr->muta.has(blow.type); });
}

/*!
 * @brief 持っている変異の部位で、順に攻撃する
 * @return 攻撃の結果。恐怖は、ダメージを与えなかった部位があれば、直前のものを引き継ぐ
 * @details 攻撃で相手が死んだら、残りの部位では攻撃しない
 */
MeleeAttackResult MutationAttack::execute()
{
    for (const auto &blow : get_blows()) {
        if (this->player_ptr->muta.has(blow.type) && !this->mdeath) {
            this->attack_with(blow);
        }
    }

    return { .fear = this->fear, .mdeath = this->mdeath };
}

/*!
 * @brief 変異ごとの打撃の性質を、攻撃する順に返す
 */
std::span<const MutationAttack::Blow> MutationAttack::get_blows()
{
    static constexpr Blow BLOWS[] = {
        { PlayerMutationType::HORNS, 2, 6, 15, _("角", "horns") },
        { PlayerMutationType::BEAK, 2, 4, 5, _("クチバシ", "beak") },
        { PlayerMutationType::SCOR_TAIL, 3, 7, 5, _("尻尾", "tail") },
        { PlayerMutationType::TRUNK, 1, 4, 35, _("象の鼻", "trunk") },
        { PlayerMutationType::TENTACLES, 2, 5, 5, _("触手", "tentacles") },
    };
    return BLOWS;
}

/*!
 * @brief 1つの部位で攻撃する
 */
void MutationAttack::attack_with(const Blow &blow)
{
    const auto m_name = monster_desc(this->player_ptr, this->monster, 0);
    const auto bonus = this->player_ptr->to_h_m + (this->player_ptr->lev * 6 / 5);
    if (!this->hits(bonus)) {
        sound(SoundKind::MISS);
        msg_print(_("ミス！ {}にかわされた。", "You miss {}."), m_name);
        return;
    }

    sound(SoundKind::HIT);
    msg_print(_("{}を{}で攻撃した。", "You hit {} with your {}."), m_name, blow.desc);
    this->deal_damage(blow, this->calc_damage(blow, bonus));
    touch_zap_player(this->monster, this->player_ptr);
}

/*!
 * @brief 攻撃が当たるか
 * @param bonus 命中の補正
 * @details 量子生物は、半分の確率でしか当たらない。乱数を引く順序が変わらないよう、命中判定は必ず行う
 */
bool MutationAttack::hits(int bonus) const
{
    const auto chance = this->player_ptr->skill_thn + (bonus * BTH_PLUS_ADJ);
    const auto &monrace = this->monster.get_monrace();
    auto is_hit = monrace.kind_flags.has_not(MonsterKindType::QUANTUM) || !randint0(2);
    is_hit &= test_hit_norm(this->player_ptr, chance, monrace.ac, this->monster.ml);
    return is_hit;
}

/*!
 * @brief 攻撃のダメージを計算する
 * @param blow 攻撃に使う部位の性質
 * @param bonus 命中の補正
 * @return 相手に与えるダメージ
 */
int MutationAttack::calc_damage(const Blow &blow, int bonus) const
{
    const auto dice_roll = Dice(blow.dice_num, blow.dice_sides).roll();
    auto damage = critical_norm(this->player_ptr, blow.weight, bonus, dice_roll, static_cast<int16_t>(bonus), HISSATSU_NONE);
    damage += this->player_ptr->to_d_m;
    if (damage < 0) {
        damage = 0;
    }

    damage = mon_damage_mod(this->player_ptr, this->monster, damage, false);
    msg_print_wizard_damage(this->player_ptr, this->monster, damage);
    if (damage > 0) {
        anger_monster(this->player_ptr, this->monster);
    }

    return damage;
}

/*!
 * @brief 相手にダメージを与える
 * @details 尻尾は毒の属性で、それ以外は通常の打撃として与える
 */
void MutationAttack::deal_damage(const Blow &blow, int damage)
{
    if (blow.type == PlayerMutationType::SCOR_TAIL) {
        project(this->player_ptr, 0, 0, this->monster.fy, this->monster.fx, damage, AttributeType::POIS, PROJECT_KILL);
        this->mdeath = !this->monster.is_valid();
        return;
    }

    MonsterDamageProcessor mdp(this->player_ptr, this->m_idx, damage, &this->fear, AttributeType::ATTACK);
    this->mdeath = mdp.mon_take_hit("");
}
