/*
 * @brief 靴に耐性等の追加効果を付与する処理
 * @date 2021/08/01
 * @author Hourier
 * @details ドラゴンブーツは必ず付与する. それ以外は確率的に付与する.
 */

#include "object-enchant/protector/apply-magic-boots.h"
#include "inventory/inventory-slot-types.h"
#include "object-enchant/object-boost.h"
#include "object-enchant/object-ego.h"
#include "sv-definition/sv-protector-types.h"
#include "system/item/item-entity.h"

/*
 * @brief コンストラクタ
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param o_ptr 強化を与えたいオブジェクトの構造体参照ポインタ
 * @param level 生成基準階
 * @param power 生成ランク
 */
BootsEnchanter::BootsEnchanter(PlayerType *player_ptr, ItemEntity *o_ptr, DEPTH level, int power)
    : AbstractProtectorEnchanter{ o_ptr, level, power }
    , player_ptr(player_ptr)
{
}

/*
 * power > 2はデバッグ専用.
 */
void BootsEnchanter::apply_magic()
{
    if (this->o_ptr->bi_key.sval() == SV_PAIR_OF_DRAGON_GREAVE) {
        dragon_resist(this->o_ptr);
        if (!one_in_(3)) {
            return;
        }
    }

    if (this->power > 1) {
        if (!this->try_become_random_artifact(this->player_ptr, *this->o_ptr, this->power, 20)) {
            this->give_requested_or_random_good_ego(*this->o_ptr, INVEN_FEET);
        }

        return;
    }

    if (this->power < -1) {
        this->o_ptr->ego_idx = get_random_ego(INVEN_FEET, false);
    }
}
