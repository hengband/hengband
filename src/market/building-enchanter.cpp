#include "market/building-enchanter.h"
#include "flavor/flavor-describer.h"
#include "flavor/object-flavor-types.h"
#include "floor/floor-object.h"
#include "game-option/disturbance-options.h"
#include "inventory/inventory-slot-types.h"
#include "market/building-util.h"
#include "object/item-use-flags.h"
#include "racial/racial-android.h"
#include "spell/spells-object.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "view/display-messages.h"
#include <fmt/format.h>

/*!
 * @brief アイテムの強化を行う。 / Enchant item
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param cost 1回毎の費用
 * @param to_hit 命中をアップさせる量
 * @param to_dam ダメージをアップさせる量
 * @param to_ac ＡＣをアップさせる量
 * @return 実際に行ったらTRUE
 */
bool enchant_item(PlayerType *player_ptr, PRICE cost, HIT_PROB to_hit, int to_dam, ARMOUR_CLASS to_ac, const ItemTester &item_tester)
{
    clear_bldg(4, 18);
    int maxenchant = (PlayerLevel::get_instance().current() / 5);
    prt(fmt::format(_("現在のあなたの技量だと、+{} まで改良できます。", "  Based on your skill, we can improve up to +{}."), maxenchant), 5, 0);
    prt(fmt::format(_(" 改良の料金は一個につき＄{} です。", "  The price for the service is {} gold per item."), cost), 7, 0);

    constexpr auto q = _("どのアイテムを改良しますか？", "Improve which item? ");
    constexpr auto s = _("改良できるものがありません。", "You have nothing to improve.");
    const auto &[item, i_idx] = choose_item(player_ptr, q, s, (USE_INVEN | USE_EQUIP | IGNORE_BOTHHAND_SLOT), item_tester);
    if (!item) {
        return false;
    }

    const PRICE total_cost = cost * item->number;
    if (player_ptr->au < total_cost) {
        const auto item_name = describe_flavor(player_ptr, *item, OD_NAME_ONLY);
        msg_print(_("{}を改良するだけのゴールドがありません！", "You do not have the gold to improve {}!"), item_name);
        return false;
    }

    bool okay = false;
    for (int i = 0; i < to_hit; i++) {
        if ((item->to_h < maxenchant) && enchant_equipment(*item, 1, (ENCH_TOHIT | ENCH_FORCE))) {
            okay = true;
            break;
        }
    }

    for (int i = 0; i < to_dam; i++) {
        if ((item->to_d < maxenchant) && enchant_equipment(*item, 1, (ENCH_TODAM | ENCH_FORCE))) {
            okay = true;
            break;
        }
    }

    for (int i = 0; i < to_ac; i++) {
        if ((item->to_a < maxenchant) && enchant_equipment(*item, 1, (ENCH_TOAC | ENCH_FORCE))) {
            okay = true;
            break;
        }
    }

    if (!okay) {
        if (flush_failure) {
            flush();
        }
        msg_print(_("改良に失敗した。", "The improvement failed."));
        return false;
    }

    const auto item_name = describe_flavor(player_ptr, *item, OD_NAME_AND_ENCHANT);
#ifdef JP
    msg_print("＄{}で{}に改良しました。", total_cost, item_name);
#else
    msg_print("Improved into {} for {} gold.", item_name, total_cost);
#endif

    player_ptr->au -= total_cost;
    if (i_idx >= INVEN_MAIN_HAND) {
        calc_android_exp(player_ptr);
    }
    return true;
}
