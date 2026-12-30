#include "market/bounty.h"
#include "autopick/autopick.h"
#include "avatar/avatar.h"
#include "core/asking-player.h"
#include "flavor/flavor-describer.h"
#include "game-option/cheat-options.h"
#include "inventory/inventory-object.h"
#include "inventory/inventory-slot-types.h"
#include "io/input-context.h"
#include "market/bounty-prize-table.h"
#include "market/building-util.h"
#include "monster-floor/place-monster-types.h"
#include "monster/monster-list.h"
#include "monster/monster-util.h"
#include "object-enchant/item-apply-magic.h"
#include "object-enchant/item-magic-applier.h"
#include "object/object-info.h"
#include "perception/object-perception.h"
#include "sv-definition/sv-other-types.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/player-type-definition.h"
#include "system/services/dungeon-service.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <algorithm>
#include <fmt/format.h>
#include <ranges>
#include <vector>

/*!
 * @brief 持ち物のうち換金できるものを 1 つずつ確かめ、プレイヤーが望めば換金する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param slots 確かめる持ち物のスロットの範囲
 * @param can_exchange 換金できるアイテムかを返す関数
 * @param unit_price 1 個あたりの賞金
 * @return 換金できるアイテムを 1 つでも持っていたか (換金を断ったものも含む)
 */
static bool exchange_items(PlayerType *player_ptr, const auto &slots, const auto &can_exchange, int unit_price)
{
    auto found = false;
    for (const auto i_idx : slots) {
        // 換金して持ち物から無くなると後ろのアイテムが詰まってくるので、同じスロットをもう一度確かめる
        while (true) {
            const auto &item = *player_ptr->inventory[i_idx];
            if (!can_exchange(item)) {
                break;
            }

            found = true;
            const auto item_name = describe_flavor(player_ptr, item, 0);
            if (!input_check(fmt::format(_("{} を換金しますか？", "Convert {} into money? "), item_name))) {
                break;
            }

            const auto reward_money = unit_price * item.number;
            player_ptr->au += reward_money;
            DeferredUpdateRequests::get_instance().request_gold_redrawing();
            msg_print(_("賞金 {}＄を手に入れた。", "You get {}gp."), reward_money);
            vary_item(player_ptr, i_idx, -item.number);
        }
    }

    return found;
}

/*!
 * @brief 賞金首の引き換え処理 / Get prize
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 換金できるものを 1 つでも持っていたか (換金を断ったものも含む)、または賞金首を渡したか
 */
bool exchange_cash(PlayerType *player_ptr)
{
    const auto is_tsuchinoko = [](const ItemEntity &item) { return MonraceList::is_tsuchinoko(item.get_monrace_id()); };
    const auto is_skeleton = [](const ItemEntity &item) { return item.bi_key == BaseitemKey(ItemKindType::MONSTER_REMAINS, SV_SKELETON); };
    auto &world = AngbandWorld::get_instance();
    const auto &today_bounty = world.get_today_bounty();
    const auto is_today_bounty = [&today_bounty](const ItemEntity &item) { return item.get_monrace().name == today_bounty.name; };

    // ツチノコは捕まえたもの・死体・骨の順に、本日の賞金首は死体・骨の順に換金する。捕まえたものだけは手に持ったものも見る
    constexpr auto pack_and_hand_slots = EnumRangeInclusive(static_cast<inventory_slot_type>(0), INVEN_SUB_HAND);
    auto change = false;
    change |= exchange_items(player_ptr, pack_and_hand_slots, [&](const ItemEntity &item) { return (item.bi_key.tval() == ItemKindType::CAPTURE) && is_tsuchinoko(item); }, 1000000);
    change |= exchange_items(player_ptr, INVEN_PACK_SLOTS, [&](const ItemEntity &item) { return item.is_corpse() && is_tsuchinoko(item); }, 200000);
    change |= exchange_items(player_ptr, INVEN_PACK_SLOTS, [&](const ItemEntity &item) { return is_skeleton(item) && is_tsuchinoko(item); }, 100000);
    change |= exchange_items(player_ptr, INVEN_PACK_SLOTS, [&](const ItemEntity &item) { return item.is_corpse() && is_today_bounty(item); }, today_bounty.level * 50 + 100);
    change |= exchange_items(player_ptr, INVEN_PACK_SLOTS, [&](const ItemEntity &item) { return is_skeleton(item) && is_today_bounty(item); }, today_bounty.level * 30 + 60);

    for (auto &[monrace_id, is_achieved] : world.bounties) {
        if (is_achieved) {
            continue;
        }

        for (const auto i_idx : INVEN_PACK_SLOTS | std::views::reverse) {
            auto &item = *player_ptr->inventory[i_idx];
            if ((item.bi_key.tval() != ItemKindType::MONSTER_REMAINS) || (item.get_monrace().idx != monrace_id)) {
                continue;
            }

            INVENTORY_IDX inventory_new;
            const auto item_name = describe_flavor(player_ptr, item, 0);
            if (!input_check(fmt::format(_("{}を渡しますか？", "Hand {} over? "), item_name))) {
                continue;
            }

            vary_item(player_ptr, i_idx, -item.number);
            chg_virtue(player_ptr, Virtue::JUSTICE, 5);
            is_achieved = true;

            const auto num = static_cast<int>(std::count_if(std::begin(world.bounties), std::end(world.bounties),
                [](const auto &bounty) { return bounty.is_achieved; }));

            msg_print(_("これで合計 {} ポイント獲得しました。", "You earned {} point{} total."), num, (num > 1 ? "s" : ""));

            ItemEntity prize_item(prize_list[num - 1]);
            ItemMagicApplier(player_ptr, &prize_item, player_ptr->current_floor_ptr->object_level, AM_NO_FIXED_ART).execute();
            object_aware(player_ptr, prize_item);
            prize_item.mark_as_known();

            /*
             * Hand it --- Assume there is an empty slot.
             * Since a corpse is handed at first,
             * there is at least one empty slot.
             */
            inventory_new = store_item_to_inventory(player_ptr, &prize_item);
            const auto got_item_name = describe_flavor(player_ptr, prize_item, 0);
            msg_print(_("{}({:c})を貰った。", "You get {} ({:c}). "), got_item_name, index_to_label(inventory_new));

            autopick_alter_item(player_ptr, inventory_new, false);
            change = true;
            break;
        }
    }

    if (change) {
        return true;
    }

    msg_print(_("賞金を得られそうなものは持っていなかった。", "You have nothing."));
    msg_erase();
    return false;
}

/*!
 * @brief 本日の賞金首情報を表示する。
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void today_target()
{
    auto &world = AngbandWorld::get_instance();
    const auto &monrace = world.get_today_bounty();
    clear_bldg(4, 18);
    c_put_str(TERM_YELLOW, _("本日の賞金首", "Wanted monster that changes from day to day"), 5, 10);
    c_put_str(TERM_YELLOW, fmt::format(_("ターゲット： {}", "target: {}"), monrace.name), 6, 10);
    prt(fmt::format(_("死体 ---- ${}", "corpse   ---- ${}"), monrace.level * 50 + 100), 8, 10);
    prt(fmt::format(_("骨   ---- ${}", "skeleton ---- ${}"), monrace.level * 30 + 60), 9, 10);
    world.knows_daily_bounty = true;
}

/*!
 * @brief ツチノコの賞金首情報を表示する。
 */
void tsuchinoko(void)
{
    clear_bldg(4, 18);
    c_put_str(TERM_YELLOW, _("一獲千金の大チャンス！！！", "Big chance for quick money!!!"), 5, 10);
    c_put_str(TERM_YELLOW, _("ターゲット：幻の珍獣「ツチノコ」", "target: the rarest animal 'Tsuchinoko'"), 6, 10);
    c_put_str(TERM_WHITE, _("生け捕り ---- $1,000,000", "catch alive ---- $1,000,000"), 8, 10);
    c_put_str(TERM_WHITE, _("死体     ----   $200,000", "corpse      ----   $200,000"), 9, 10);
    c_put_str(TERM_WHITE, _("骨       ----   $100,000", "bones       ----   $100,000"), 10, 10);
}

/*!
 * @brief 通常の賞金首情報を表示する。
 */
void show_bounty(void)
{
    clear_bldg(4, 18);
    prt(_("死体を持ち帰れば報酬を差し上げます。", "Offer a prize when you bring a wanted monster's corpse"), 4, 10);
    c_put_str(TERM_YELLOW, _("現在の賞金首", "Wanted monsters"), 6, 10);
    const auto &monraces = MonraceList::get_instance();
    const auto &world = AngbandWorld::get_instance();
    const int size_bounties = std::ssize(world.bounties);
    auto y = 0;
    for (auto i = 0; i < size_bounties; i++) {
        const auto &[monrace_id, is_achieved] = world.bounties[i];
        const auto &monrace = monraces.get_monrace(monrace_id);
        const auto color = is_achieved ? TERM_RED : TERM_WHITE;
        const auto done_mark = is_achieved ? _("(済)", "(done)") : "";
        c_prt(color, fmt::format("{} {}", monrace.name, done_mark), y + 7, 10);
        y = (y + 1) % 10;
        if (!y && (i < size_bounties - 1)) {
            constexpr auto prompt = _("何かキーを押してください", "Hit any key.");
            prt(prompt, 0, 0);
            (void)input_key_with_context(InputKind::ANY_KEY, prompt);
            prt("", 0, 0);
            clear_bldg(7, 18);
        }
    }
}

/*!
 * @brief 今日の賞金首を確定する
 * @param PlayerType プレイヤーへの参照ポインタ
 */
void determine_daily_bounty(PlayerType *player_ptr)
{
    const auto max_dungeon_level = std::max(DungeonService::find_max_level(), 3);
    get_mon_num_prep_bounty(*player_ptr->current_floor_ptr);
    auto &world = AngbandWorld::get_instance();
    while (true) {
        world.today_mon = get_mon_num(*player_ptr->current_floor_ptr, std::min(max_dungeon_level / 2, 40), max_dungeon_level, PM_ARENA);
        const auto &monrace = world.get_today_bounty();
        if (cheat_hear) {
            msg_print(_("日替わり候補: {} ", "Today's candidate: {} "), monrace.name);
        }

        if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
            continue;
        }

        if (monrace.population_flags.has_any_of({ MonsterPopulationType::NAZGUL, MonsterPopulationType::ONLY_ONE, MonsterPopulationType::BUNBUN_STRIKER })) {
            continue;
        }

        if (monrace.misc_flags.has(MonsterMiscType::MULTIPLY)) {
            continue;
        }

        if (!monrace.drop_flags.has_all_of({ MonsterDropType::DROP_CORPSE, MonsterDropType::DROP_SKELETON })) {
            continue;
        }

        if (monrace.rarity > 10) {
            continue;
        }

        world.knows_daily_bounty = false;
        return;
    }
}

/*!
 * @brief 賞金首となるユニークを確定する / Determine bounty uniques
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void determine_bounty_uniques(PlayerType *player_ptr)
{
    get_mon_num_prep_bounty(*player_ptr->current_floor_ptr);
    const auto &monraces = MonraceList::get_instance();
    auto is_suitable_for_bounty = [&monraces](auto monrace_id) {
        const auto &monrace = monraces.get_monrace(monrace_id);
        auto is_suitable = monrace.kind_flags.has(MonsterKindType::UNIQUE);
        is_suitable &= monrace.drop_flags.has_any_of({ MonsterDropType::DROP_CORPSE, MonsterDropType::DROP_SKELETON });
        is_suitable &= monrace.rarity <= 100;
        is_suitable &= !monraces.can_unify_separate(monrace_id);
        return is_suitable;
    };

    // 賞金首とするモンスターの種族IDのリストを生成
    std::vector<MonraceId> bounty_monrace_ids;
    auto &world = AngbandWorld::get_instance();
    while (bounty_monrace_ids.size() < std::size(world.bounties)) {
        const auto monrace_id = get_mon_num(*player_ptr->current_floor_ptr, 0, MAX_DEPTH - 1, PM_ARENA);
        if (!is_suitable_for_bounty(monrace_id)) {
            continue;
        }

        const auto is_already_selected = std::any_of(bounty_monrace_ids.begin(), bounty_monrace_ids.end(),
            [monrace_id](auto bounty_monrace_id) { return monrace_id == bounty_monrace_id; });
        if (!is_already_selected) {
            bounty_monrace_ids.push_back(monrace_id);
        }
    }

    // モンスターのLVで昇順に並び替える
    std::sort(bounty_monrace_ids.begin(), bounty_monrace_ids.end(),
        [&monraces](auto id1, auto id2) {
            return monraces.order_level(id2, id1);
        });

    // 賞金首情報を設定
    std::transform(bounty_monrace_ids.begin(), bounty_monrace_ids.end(), std::begin(world.bounties),
        [](auto monrace_id) -> bounty_type {
            return { monrace_id, false };
        });
}
