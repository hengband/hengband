#include "store/sell-order.h"
#include "action/weapon-shield.h"
#include "autopick/autopick.h"
#include "avatar/avatar.h"
#include "core/asking-player.h"
#include "core/stuff-handler.h"
#include "flavor/flavor-describer.h"
#include "flavor/object-flavor-types.h"
#include "floor/floor-object.h"
#include "game-option/play-record-options.h"
#include "inventory/inventory-object.h"
#include "inventory/inventory-slot-types.h"
#include "io/write-diary.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "object-enchant/item-feeling.h"
#include "object/item-use-flags.h"
#include "object/object-info.h"
#include "object/object-stack.h"
#include "object/object-value.h"
#include "perception/simple-perception.h"
#include "racial/racial-android.h"
#include "spell-kind/spells-perception.h"
#include "store/home.h"
#include "store/pricing.h"
#include "store/say-comments.h"
#include "store/service-checker.h"
#include "store/store-owners.h"
#include "store/store-screen.h"
#include "store/store.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "view/display-messages.h"
#include "view/display-store.h"
#include "view/object-describer.h"
#include <fmt/format.h>
#include <tl/optional.hpp>

/*!
 * @brief プレイヤーが売却する時の確認プロンプト / Prompt to sell for the price
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param store 売却先の店舗
 * @param o_ptr オブジェクトの構造体参照ポインタ
 * @return プレイヤーが売却するなら売値、売却しないならnullopt
 */
static tl::optional<int> prompt_to_sell(PlayerType *player_ptr, const Store &store, ItemEntity *o_ptr)
{
    auto price_ask = price_item(player_ptr, o_ptr->calc_price(), store, StoreTradeType::PLAYER_SELLS);

    price_ask = std::min(price_ask, store.get_owner().max_cost);
    price_ask = clamp_price(int64_t{ price_ask } * o_ptr->number);
    const auto s = fmt::format(_("売値 ${} で売りますか？", "Do you sell for ${}? "), price_ask);
    if (input_check_strict(player_ptr, s, UserCheck::DEFAULT_Y)) {
        return price_ask;
    }

    return tl::nullopt;
}

/*!
 * @brief 店からの売却処理のメインルーチン /
 * Sell an item to the store (or home)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param screen 売却先の店舗の画面
 */
void store_sell(PlayerType *player_ptr, StoreScreen &screen)
{
    auto &store = screen.get_store();
    const auto store_num = store.get_sale_type();
    concptr q; //!< @note プロンプトメッセージ
    concptr s_none; //!< @note 売る/置くものがない場合のメッセージ
    concptr s_full; //!< @note もう置けない場合のメッセージ
    switch (store_num) {
    case StoreSaleType::HOME:
        q = _("どのアイテムを置きますか? ", "Drop which item? ");
        s_none = _("置けるアイテムを持っていません。", "You don't have any items to drop.");
        s_full = _("我が家にはもう置く場所がない。", "Your home is full.");
        break;
    case StoreSaleType::MUSEUM:
        q = _("どのアイテムを寄贈しますか? ", "Give which item? ");
        s_none = _("寄贈できるアイテムを持っていません。", "You don't have any items to give.");
        s_full = _("博物館はもう満杯だ。", "The Museum is full.");
        break;
    default:
        q = _("どのアイテムを売りますか? ", "Sell which item? ");
        s_none = _("欲しい物がないですねえ。", "You have nothing that I want.");
        s_full = _("すいませんが、店にはもう置く場所がありません。", "I have not the room in my store to keep it.");
        break;
    }

    const auto options = USE_EQUIP | USE_INVEN | USE_FLOOR | IGNORE_BOTHHAND_SLOT;
    const auto &[item, i_idx] = choose_item(player_ptr, q, s_none, options, FuncItemTester([store_num](const ItemEntity *item) { return store_will_buy(item, store_num); }));
    if (!item) {
        return;
    }

    if ((i_idx >= INVEN_MAIN_HAND) && item->is_cursed()) {
        msg_print(_("ふーむ、どうやらそれは呪われているようだね。", "Hmmm, it seems to be cursed."));
        sense_curse(player_ptr, i_idx);
        return;
    }

    auto amt = 1;
    if (item->number > 1) {
        amt = input_quantity(item->number);
        if (amt <= 0) {
            return;
        }
    }

    auto selling_item = item->clone();
    selling_item.number = amt;

    if (item->is_wand_rod()) {
        selling_item.pval = item->pval * amt / item->number;
    }

    if ((store_num != StoreSaleType::HOME) && (store_num != StoreSaleType::MUSEUM)) {
        selling_item.inscription.reset();
        selling_item.feeling = FEEL_NONE;
    }

    if (!store_check_num(&selling_item, store)) {
        msg_print(s_full);
        return;
    }

    auto placed = false;
    if ((store_num != StoreSaleType::HOME) && (store_num != StoreSaleType::MUSEUM)) {
        const auto item_name = describe_flavor(player_ptr, selling_item, 0);
        msg_print(_("{}({:c})を売却する。", "Selling {} ({:c})."), item_name, index_to_label(i_idx));
        msg_erase();

        auto res = prompt_to_sell(player_ptr, store, &selling_item);
        placed = res.has_value();
        if (placed) {
            const auto price = *res;
            store_owner_says_comment(price, store_num);

            sound(SoundKind::SELL);
            if (store_num == StoreSaleType::BLACK) {
                chg_virtue(player_ptr, Virtue::JUSTICE, -1);
            }

            const auto tval = item->bi_key.tval();
            if ((tval == ItemKindType::BOTTLE) && (store_num != StoreSaleType::HOME)) {
                chg_virtue(player_ptr, Virtue::NATURE, 1);
            }

            player_ptr->au = clamp_price(int64_t{ player_ptr->au } + price);
            store_prt_gold(screen, player_ptr->au);
            const auto dummy = int64_t{ selling_item.calc_price() } * selling_item.number;

            identify_item(player_ptr, item.get());
            auto sold_item = item->clone();
            sold_item.number = amt;
            sold_item.set_identification_flag(IdentificationFlag::STORE);

            if (item->is_wand_rod()) {
                sold_item.pval = item->pval * amt / item->number;
            }

            const auto value = int64_t{ sold_item.calc_price() } * sold_item.number;
            const auto sold_item_name = describe_flavor(player_ptr, sold_item, 0);
            msg_print(_("{}を ${}で売却しました。", "You sold {} for {} gold."), sold_item_name, price);

            if (record_sell) {
                exe_write_diary(*player_ptr->current_floor_ptr, DiaryKind::SELL, 0, sold_item_name);
            }

            if (!((tval == ItemKindType::FIGURINE) && (value > 0))) {
                purchase_analyze(player_ptr, price, value, dummy);
            }

            distribute_charges(item.get(), &sold_item, amt);
            sold_item.timeout = 0;
            inven_item_increase(player_ptr, i_idx, -amt);
            inven_item_describe(player_ptr, i_idx);
            if (item->number > 0) {
                autopick_alter_item(player_ptr, i_idx, false);
            }

            inven_item_optimize(player_ptr, i_idx);
            const auto item_pos = store.carry(sold_item);
            if (item_pos) {
                screen.show_page_containing(*item_pos);
                display_store_inventory(player_ptr, screen);
            }
        }
    } else if (store_num == StoreSaleType::MUSEUM) {
        const auto museum_item_name = describe_flavor(player_ptr, selling_item, OD_NAME_ONLY);
        if (-1 == store_check_num(&selling_item, store)) {
            msg_print(_("それと同じ品物は既に博物館にあるようです。", "The Museum already has one of those items."));
        } else {
            msg_print(_("博物館に寄贈したものは取り出すことができません！！", "You cannot take back items which have been donated to the Museum!!"));
        }

        if (!input_check(fmt::format(_("本当に{}を寄贈しますか？", "Really give {} to the Museum? "), museum_item_name))) {
            return;
        }

        identify_item(player_ptr, &selling_item);
        selling_item.set_identification_flag(IdentificationFlag::FULL_KNOWN);

        distribute_charges(item.get(), &selling_item, amt);
        msg_print(_("{}を置いた。({:c})", "You drop {} ({:c})."), museum_item_name, index_to_label(i_idx));
        placed = true;

        vary_item(player_ptr, i_idx, -amt);

        int item_pos = home_carry(player_ptr, store, &selling_item);
        if (item_pos >= 0) {
            screen.show_page_containing(item_pos);
            display_store_inventory(player_ptr, screen);
        }
    } else {
        distribute_charges(item.get(), &selling_item, amt);
        const auto item_name = describe_flavor(player_ptr, selling_item, 0);
        msg_print(_("{}を置いた。({:c})", "You drop {} ({:c})."), item_name, index_to_label(i_idx));
        placed = true;
        vary_item(player_ptr, i_idx, -amt);
        int item_pos = home_carry(player_ptr, store, &selling_item);
        if (item_pos >= 0) {
            screen.show_page_containing(item_pos);
            display_store_inventory(player_ptr, screen);
        }
    }

    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(StatusRecalculatingFlag::BONUS);
    dur.set_flag(SubWindowRedrawingFlag::PLAYER);
    handle_stuff(player_ptr);

    if (placed && (i_idx >= INVEN_MAIN_HAND)) {
        calc_android_exp(player_ptr);
        verify_equip_slot(player_ptr, i_idx);
    }
}
