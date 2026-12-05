/*!
 * @brief 矢類のアイテムを強化する処理
 * @date 2022/03/11
 * @author Hourier
 */

#include "object-enchant/weapon/apply-magic-arrow.h"
#include "floor/floor-base-definitions.h"
#include "inventory/inventory-slot-types.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"

/*!
 * @brief 矢類強化クラスのコンストラクタ
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param o_ptr 強化を与えたいオブジェクトの構造体参照ポインタ
 * @param level 生成基準階
 * @param power 生成ランク
 */
ArrowEnchanter::ArrowEnchanter(PlayerType *player_ptr, ItemEntity *o_ptr, DEPTH level, int power)
    : AbstractWeaponEnchanter(o_ptr, level, power)
    , player_ptr(player_ptr)
{
}

/*!
 * @brief 矢類に生成ランクごとの強化を与えるサブルーチン
 * @details power > 2はデバッグ専用.
 */
void ArrowEnchanter::apply_magic()
{
    this->decide_skip();
    if (this->should_skip) {
        return;
    }

    this->give_killing_bonus();
    if (this->power > 1) {
        if (this->try_become_random_artifact(this->player_ptr, *this->o_ptr, this->power, 0)) {
            return;
        }

        this->give_requested_or_random_good_ego(*this->o_ptr, INVEN_AMMO);
        auto &dice = this->o_ptr->damage_dice;
        while (one_in_(10 * dice.maxroll())) {
            dice.num++;
        }

        if (dice.num > 9) {
            dice.num = 9;
        }

        return;
    }

    if (this->power < -1) {
        if (randint0(MAX_DEPTH) < this->level) {
            this->o_ptr->ego_idx = get_random_ego(INVEN_AMMO, false);
        }
    }
}
