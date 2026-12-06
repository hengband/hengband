#include "object-enchant/weapon/abstract-weapon-enchanter.h"
#include "object-enchant/object-boost.h"
#include "object/tval-types.h"
#include "sv-definition/sv-weapon-types.h"
#include "system/gamevalue.h"
#include "system/item/item-entity.h"
#include <algorithm>

AbstractWeaponEnchanter::AbstractWeaponEnchanter(ItemEntity *o_ptr, DEPTH level, int power)
    : o_ptr(o_ptr)
    , level(level)
    , power(power)
{
}

void AbstractWeaponEnchanter::decide_skip()
{
    if (this->power == 0) {
        this->should_skip = true;
    }
}

/*!
 * @brief 武器に殺戮修正を付与する
 */
void AbstractWeaponEnchanter::give_killing_bonus()
{
    if (this->should_skip) {
        return;
    }

    auto tohit1 = static_cast<short>(randint1(5) + m_bonus(5, this->level));
    auto todam1 = static_cast<short>(randint1(5) + m_bonus(5, this->level));
    auto tohit2 = static_cast<short>(m_bonus(10, this->level));
    auto todam2 = static_cast<short>(m_bonus(10, this->level));

    if (this->o_ptr->is_ammo()) {
        tohit2 = (tohit2 + 1) / 2;
        todam2 = (todam2 + 1) / 2;
    }

    if (this->power > 0) {
        this->o_ptr->to_h += tohit1;
        this->o_ptr->to_d += todam1;
        if (this->power > 1) {
            this->o_ptr->to_h += tohit2;
            this->o_ptr->to_d += todam2;
        }

        return;
    }

    if (this->power < 0) {
        this->o_ptr->to_h -= tohit1;
        this->o_ptr->to_d -= todam1;
        if (this->power < -1) {
            this->o_ptr->to_h -= tohit2;
            this->o_ptr->to_d -= todam2;
        }

        if (this->o_ptr->to_h + this->o_ptr->to_d < 0) {
            this->o_ptr->curse_flags.set(CurseTraitType::CURSED);
        }
    }
}

/*!
 * @brief 1/(10×ダイスの最大値) の確率で当たる限りダメージダイスの数を増やす
 * @details 増やした後のダイスの数 (総数) は生成時の上限 MAX_GENERATED_DICE_NUM で止める
 */
void AbstractWeaponEnchanter::add_extra_damage_dice()
{
    auto &dice = this->o_ptr->damage_dice;
    while (one_in_(10 * dice.maxroll())) {
        dice.num++;
    }

    dice.num = std::min(dice.num, MAX_GENERATED_DICE_NUM);
}
