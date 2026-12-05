#include "object-hook/hook-armor.h"
#include "inventory/inventory-slot-types.h"
#include "mind/mind-snatcher.h"
#include "object/object-info.h"
#include "player/player-sex.h"
#include "sv-definition/sv-armor-types.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"

/*!
 * @brief オブジェクトを防具として装備できるかの判定 / The "wearable" tester
 * @param o_ptr 判定するオブジェクトの構造体参照ポインタ
 * @return オブジェクトが防具として装備できるならTRUEを返す。
 */
bool item_tester_hook_wear(PlayerType *player_ptr, const ItemEntity *o_ptr)
{
    if (o_ptr->bi_key == BaseitemKey(ItemKindType::SOFT_ARMOR, SV_ABUNAI_MIZUGI)) {
        if (player_ptr->psex == SEX_MALE) {
            return false;
        }
    }

    // 憑依術師は、憑依先の身体が装備できない部位のものは装備できない
    const auto slot = wield_slot(player_ptr, *o_ptr);
    if (is_snatcher(player_ptr) && !can_snatcher_wield(player_ptr, slot)) {
        return false;
    }

    /* Check for a usable slot */
    if (slot >= INVEN_MAIN_HAND) {
        return true;
    }

    return false;
}
