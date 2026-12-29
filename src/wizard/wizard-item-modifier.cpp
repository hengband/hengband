#include "wizard/wizard-item-modifier.h"
#include "artifact/fixed-art-generator.h"
#include "artifact/fixed-art-types.h"
#include "artifact/random-art-effects.h"
#include "artifact/random-art-generator.h"
#include "core/asking-player.h"
#include "core/stuff-handler.h"
#include "core/window-redrawer.h"
#include "flavor/flavor-describer.h"
#include "flavor/object-flavor-types.h"
#include "floor/floor-object.h"
#include "game-option/cheat-options.h"
#include "game-option/cheat-types.h"
#include "inventory/inventory-slot-types.h"
#include "io/input-key-acceptor.h"
#include "io/input-key-requester.h"
#include "locale/multibyte-char.h"
#include "object-enchant/item-apply-magic.h"
#include "object-enchant/item-magic-applier.h"
#include "object-enchant/object-ego.h"
#include "object-enchant/tr-types.h"
#include "object/item-use-flags.h"
#include "object/object-info.h"
#include "object/object-mark-types.h"
#include "object/object-value.h"
#include "spell-kind/spells-perception.h"
#include "spell/spells-object.h"
#include "system/artifact/artifact-definition.h"
#include "system/artifact/artifact-list.h"
#include "system/artifact/artifact-record.h"
#include "system/baseitem/baseitem-record.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "system/system-variables.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "term/z-rand.h"
#include "util/bit-flags-calculator.h"
#include "util/finalizer.h"
#include "util/int-char-converter.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "wizard/wizard-messages.h"
#include "wizard/wizard-special-process.h"
#include "world/world.h"
#include <algorithm>
#include <fmt/format.h>
#include <limits>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

constexpr auto BASEITEM_MAX_DEPTH = 110; /*!< アイテムの階層毎生成率を表示する最大階 */

namespace {
/*!
 * @brief アイテム設定コマンド一覧表
 */
constexpr auto wizard_sub_menu_table = std::to_array({
    std::make_tuple('a', _("アーティファクト出現フラグリセット", "Restore aware flag of fixed artifact")),
    std::make_tuple('A', _("アーティファクトを出現済みにする", "Make a fixed artifact awared")),
    std::make_tuple('B', _("フロア相当の呪物ドロップ", "Drop cursed item")),
    std::make_tuple('c', _("フロア相当の一般品獲得ドロップ (★不許可)", "Drop normal item (excluding fixed artifacts)")),
    std::make_tuple('C', _("フロア相当の一般品獲得ドロップ (★許可)", "Drop normal item (including fixed artifacts)")),
    std::make_tuple('d', _("フロア相当の上質品獲得ドロップ", "Drop good item")),
    std::make_tuple('D', _("フロア相当の高級品獲得ドロップ", "Drop excellent item")),
    std::make_tuple('e', _("フロア相当のエゴ品獲得ドロップ", "Drop excellent item")),
    std::make_tuple('E', _("フロア相当の特別品獲得ドロップ", "Drop special item")),
    std::make_tuple('f', _("*鑑定*", "*Idenfity*")),
    std::make_tuple('i', _("鑑定", "Idenfity")),
    std::make_tuple('I', _("インベントリ全*鑑定*", "Idenfity all items fully in inventory")),
    std::make_tuple('l', _("指定アイテム番号まで一括鑑定", "Make items awared to target item id")),
    std::make_tuple('U', _("発動を変更する", "Modify item activation")),
    std::make_tuple('w', _("願い", "Wishing")),
});

/*!
 * @brief ゲーム設定コマンドの一覧を表示する
 */
void display_wizard_sub_menu()
{
    for (auto y = 1U; y <= wizard_sub_menu_table.size(); y++) {
        term_erase(14, y, 64);
    }

    int r = 1;
    int c = 15;
    for (const auto &[symbol, desc] : wizard_sub_menu_table) {
        std::stringstream ss;
        ss << symbol << ") " << desc;
        put_str(ss.str(), r++, c);
    }
}
}

void wiz_restore_aware_flag_of_fixed_arfifact(FixedArtifactId reset_artifact_idx, bool aware = false);
void wiz_modify_item_activation(PlayerType *player_ptr);
void wiz_identify_full_inventory(PlayerType *player_ptr);

static void wiz_item_drop(PlayerType *player_ptr, const int num_items, const EnumClassFlagGroup<ItemMagicAppliance> &appliance)
{
    uint mode = AM_NONE;
    const auto is_cursed = appliance.has(ItemMagicAppliance::CURSED);
    if (is_cursed) {
        mode |= AM_CURSED;
    }

    if (appliance.has(ItemMagicAppliance::GOOD)) {
        mode |= AM_GOOD;
    }

    if (appliance.has(ItemMagicAppliance::GREAT)) {
        mode |= AM_GREAT;
    }

    if (appliance.has(ItemMagicAppliance::SPECIAL)) {
        mode |= AM_SPECIAL;
    }

    for (auto i = 0; i < num_items; i++) {
        auto item = make_object(player_ptr, mode);
        if (!item) {
            continue;
        }

        if (is_cursed && !item->is_cursed()) {
            i--;
            continue;
        }

        if (appliance.has(ItemMagicAppliance::EGO) && !item->is_ego()) {
            i--;
            continue;
        }

        if (!drop_near(player_ptr, *item, player_ptr->get_position())) {
            msg_print_wizard(*player_ptr->current_floor_ptr, CHEAT_OBJECT, "No item dropping space!");
            return;
        }
    }
}

/*!
 * @brief ゲーム設定コマンドの入力を受け付ける
 * @param player_ptr プレイヤーの情報へのポインタ
 */
void wizard_item_modifier(PlayerType *player_ptr)
{
    screen_save();
    display_wizard_sub_menu();

    const auto command = input_command("Player Command: ");
    const auto cmd = command.value_or(ESCAPE);
    screen_load();

    switch (cmd) {
    case ESCAPE:
    case ' ':
    case '\n':
    case '\r':
        break;
    case 'a':
        wiz_restore_aware_flag_of_fixed_arfifact(i2enum<FixedArtifactId>(command_arg));
        break;
    case 'A':
        wiz_restore_aware_flag_of_fixed_arfifact(i2enum<FixedArtifactId>(command_arg), true);
        break;
    case 'B':
        command_arg = std::clamp<short>(command_arg, 1, 999);
        wiz_item_drop(player_ptr, command_arg, { ItemMagicAppliance::CURSED });
        break;
    case 'c':
        command_arg = std::clamp<short>(command_arg, 1, 999);
        wiz_item_drop(player_ptr, command_arg, { ItemMagicAppliance::NO_FIXED_ART });
        break;
    case 'C':
        command_arg = std::clamp<short>(command_arg, 1, 999);
        wiz_item_drop(player_ptr, command_arg, {});
        break;
    case 'd':
        command_arg = std::clamp<short>(command_arg, 1, 999);
        wiz_item_drop(player_ptr, command_arg, { ItemMagicAppliance::GOOD });
        break;
    case 'D':
        command_arg = std::clamp<short>(command_arg, 1, 999);
        wiz_item_drop(player_ptr, command_arg, { ItemMagicAppliance::GOOD, ItemMagicAppliance::GREAT });
        break;
    case 'e':
        command_arg = std::clamp<short>(command_arg, 1, 999);
        wiz_item_drop(player_ptr, command_arg, { ItemMagicAppliance::GOOD, ItemMagicAppliance::GREAT, ItemMagicAppliance::EGO });
        break;
    case 'E':
        command_arg = std::clamp<short>(command_arg, 1, 999);
        wiz_item_drop(player_ptr, command_arg, { ItemMagicAppliance::GOOD, ItemMagicAppliance::GREAT, ItemMagicAppliance::SPECIAL });
        break;
    case 'f':
        identify_fully(player_ptr, false);
        break;
    case 'i':
        (void)ident_spell(player_ptr, false);
        break;
    case 'I':
        wiz_identify_full_inventory(player_ptr);
        break;
    case 'l':
        wiz_learn_items_all(player_ptr);
        break;
    case 'U':
        wiz_modify_item_activation(player_ptr);
        break;
    case 'w':
        do_cmd_wishing(player_ptr, -1, true, true, true);
        break;
    }
}

/*!
 * @brief 固定アーティファクトの出現フラグをリセットする
 * @param fa_id 指定したアーティファクトID
 */
void wiz_restore_aware_flag_of_fixed_arfifact(FixedArtifactId fa_id, bool aware)
{
    auto &artifact_records = ArtifactRecords::get_instance();
    const auto max_a_idx = enum2i(artifact_records.crbegin()->first);
    const auto message = aware ? "Modified." : "Restored.";
    if (fa_id != FixedArtifactId::NONE) {
        artifact_records.set_generated(fa_id, aware);
        msg_print(message);
        return;
    }

    const auto input_artifact_id = input_numerics("Artifact ID", 1, max_a_idx, FixedArtifactId::GALADRIEL_PHIAL);
    if (!input_artifact_id) {
        return;
    }

    artifact_records.set_generated(*input_artifact_id, aware);
    msg_print(message);
}

/*!
 * @brief オブジェクトに発動を追加する/変更する
 * @param catser_ptr プレイヤー情報への参照ポインタ
 */
void wiz_modify_item_activation(PlayerType *player_ptr)
{
    constexpr auto q = _("どのアイテムの発動を変更しますか？ ", "Which item? ");
    constexpr auto s = _("発動を変更するアイテムがない。", "Nothing to do with.");
    const auto &[item, i_idx] = choose_item(player_ptr, q, s, USE_EQUIP | USE_INVEN | USE_FLOOR | IGNORE_BOTHHAND_SLOT);
    if (!item) {
        return;
    }

    constexpr auto min = enum2i(RandomArtActType::NONE);
    constexpr auto max = enum2i(RandomArtActType::MAX) - 1;
    const auto act_id = input_numerics<RandomArtActType>("Activation ID", min, max);
    if (!act_id) {
        return;
    }

    auto act_idx = *act_id;
    item->art_flags.set(TR_ACTIVATE);
    item->activation_id = act_idx;
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.request_inventory_arrangement();
    dur.request_item_lists_redrawing();
}

/*!
 * @brief インベントリ内のアイテムを全て*鑑定*済みにする
 * @param catser_ptr プレイヤー情報への参照ポインタ
 */
void wiz_identify_full_inventory(PlayerType *player_ptr)
{
    for (const auto i_idx : INVEN_ALL_SLOTS) {
        auto *o_ptr = player_ptr->inventory[i_idx].get();
        if (!o_ptr->is_valid()) {
            continue;
        }

        auto &baseitem_record = o_ptr->get_baseitem_record();
        baseitem_record.mark_awareness(true); //!< @note 記録には残さない.
        o_ptr->mark_as_known();
        o_ptr->set_identification_flag(IdentificationFlag::FULL_KNOWN);
        o_ptr->marked.set(OmType::TOUCHED);
    }

    auto &dur = DeferredUpdateRequests::get_instance();
    dur.request_inventory_arrangement();
    dur.request_item_lists_redrawing();
}

/*!
 * @brief アイテムの階層毎生成率を表示する / Output a rarity graph for a type of object.
 * @param bi_key ベースアイテムのキー
 * @param home ベースアイテムの基本の生成階 (定義の level)。この階を含む行を赤く表示する (表示する最後の階より深ければ最後の行)
 * @param row 表示列
 * @param col 表示行
 * @details 基本の生成階は、生成表に項目の無いベースアイテム (natural_generation: false のものなど) でも分かるよう、
 * 生成表ではなく定義の level から受け取る。
 */
static void prt_alloc(const BaseitemKey &bi_key, int home, TERM_LEN row, TERM_LEN col)
{
    uint32_t rarity[BASEITEM_MAX_DEPTH]{};
    uint32_t total[BASEITEM_MAX_DEPTH]{};
    int32_t display[22]{};

    for (auto i = 0; i < BASEITEM_MAX_DEPTH; i++) {
        auto total_frac = 0;
        constexpr auto magnificant = CHANCE_BASEITEM_LEVEL_BOOST * BASEITEM_MAX_DEPTH;
        for (const auto &entry : BaseitemAllocationTable::get_instance()) {
            auto prob = 0;
            if (entry.level <= i) {
                prob = entry.prob1 * magnificant;
            } else if (entry.level - 1 > 0) {
                prob = entry.prob1 * i * BASEITEM_MAX_DEPTH / (entry.level - 1);
            }

            total[i] += prob / magnificant;
            total_frac += prob % magnificant;

            if (entry.is_same_bi_key(bi_key)) {
                rarity[i] += prob / magnificant;
            }
        }

        total[i] += total_frac / magnificant;
    }

    for (auto i = 0; i < 22; i++) {
        auto possibility = 0;
        for (int j = i * BASEITEM_MAX_DEPTH / 22; j < (i + 1) * BASEITEM_MAX_DEPTH / 22; j++) {
            possibility += rarity[j] * 100000 / total[j];
        }

        display[i] = possibility / 5;
    }

    // 表示する最後の階より深い品 (INSTA_ART の指輪など) も、最後の行に印を付ける
    const auto home_depth = std::min(home, BASEITEM_MAX_DEPTH - 1);
    for (auto i = 0; i < 22; i++) {
        term_putch(col, row + i + 1, { TERM_WHITE, '|' });
        prt(fmt::format("{:2}F", (i * 5)), row + i + 1, col);
        const auto is_home = (i * BASEITEM_MAX_DEPTH / 22 <= home_depth) && (home_depth < (i + 1) * BASEITEM_MAX_DEPTH / 22);
        c_prt(is_home ? TERM_RED : TERM_WHITE, fmt::format("{:3}.{:03}%", display[i] / 1000, display[i] % 1000), row + i + 1, col + 3);
    }

    concptr r = "+---Rate---+";
    prt(r, row, col);
}

/*!
 * @brief 32ビット変数のビット配列を並べて描画する / Output a long int in binary format.
 */
static void prt_binary(BIT_FLAGS flags, const int row, int col)
{
    uint32_t bitmask;
    for (int i = bitmask = 1; i <= 32; i++, bitmask *= 2) {
        if (flags & bitmask) {
            term_putch(col++, row, { TERM_BLUE, '*' });
        } else {
            term_putch(col++, row, { TERM_WHITE, '-' });
        }
    }
}

/*!
 * @brief アイテムの詳細ステータスを表示する /
 * Change various "permanent" player variables.
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param o_ptr 詳細を表示するアイテム情報の参照ポインタ
 */
static void wiz_display_item(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    auto get_seq_32bits = [](const TrFlags &flags, uint start) {
        BIT_FLAGS result = 0U;
        for (auto i = 0U; i < 32 && start + i < flags.size(); i++) {
            if (flags.has(i2enum<tr_type>(start + i))) {
                result |= 1U << i;
            }
        }
        return result;
    };
    int j = 13;
    for (int i = 1; i <= 23; i++) {
        prt("", i, j - 2);
    }

    prt_alloc(o_ptr->bi_key, o_ptr->get_baseitem_level(), 1, 0);
    const auto item_name = describe_flavor(player_ptr, *o_ptr, OD_STORE);
    prt(item_name, 2, j);

    auto line = 4;
    const auto &bi_key = o_ptr->bi_key;
    const auto item_level = o_ptr->get_baseitem_level();
    prt(fmt::format("kind = {:<5}  level = {:<4}  tval = {:<5}  sval = {:<5}", o_ptr->bi_id, item_level, enum2i(bi_key.tval()), *bi_key.sval()), line, j);
    prt(fmt::format("number = {:<3}  wgt = {:<6}  ac = {:<5}    damage = {}", o_ptr->number, o_ptr->weight, o_ptr->ac, o_ptr->damage_dice.to_string()), ++line, j);
    prt(fmt::format("pval = {:<5}  toac = {:<5}  tohit = {:<4}  todam = {:<4}", o_ptr->pval, o_ptr->to_a, o_ptr->to_h, o_ptr->to_d), ++line, j);
    prt(fmt::format("fixed_artifact_id = {:<4}  ego_idx = {:<4}  cost = {}", enum2i(o_ptr->fa_id), enum2i(o_ptr->ego_idx), object_value_real(o_ptr)), ++line, j);
    prt(fmt::format("special flags = {:02x}  activation_id = {:<4}  timeout = {}", static_cast<uint8_t>(o_ptr->get_identification_flags().to_ulong()), enum2i(o_ptr->activation_id), o_ptr->timeout), ++line, j);
    prt(fmt::format("chest_level = {:<4}  fuel = {}", o_ptr->chest_level, o_ptr->fuel), ++line, j);
    prt(fmt::format("smith_hit = {:<4}  smith_damage = {:<4}", o_ptr->smith_hit, o_ptr->smith_damage), ++line, j);
    prt(fmt::format("cursed  = {:<4X}  captured_monster_speed = {:<4}", o_ptr->curse_flags.to_ulong(), o_ptr->captured_monster_speed), ++line, j);
    prt(fmt::format("captured_monster_cur_hp = {:<4}  captured_monster_max_hp = {:<4}", o_ptr->captured_monster_current_hp, o_ptr->captured_monster_max_hp), ++line, j);

    const auto flags = o_ptr->get_flags();
    prt("+------------FLAGS1------------+", ++line, j);
    prt("AFFECT........SLAY........BRAND.", ++line, j);
    prt("      mf      cvae      xsqpaefc", ++line, j);
    prt("siwdccsossidsahanvudotgddhuoclio", ++line, j);
    prt("tnieohtctrnipttmiinmrrnrrraiierl", ++line, j);
    prt("rtsxnarelcfgdkcpmldncltggpksdced", ++line, j);
    prt_binary(get_seq_32bits(flags, 32 * 0), ++line, j);

    prt("+------------FLAGS2------------+", ++line, j);
    prt("SUST....IMMUN.RESIST............", ++line, j);
    prt("      reaefctrpsaefcpfldbc sn   ", ++line, j);
    prt("siwdcciaclioheatcliooeialoshtncd", ++line, j);
    prt("tnieohdsierlrfraierliatrnnnrhehi", ++line, j);
    prt("rtsxnaeydcedwlatdcedsrekdfddrxss", ++line, j);
    prt_binary(get_seq_32bits(flags, 32 * 1), ++line, j);

    line = 13;
    prt("+------------FLAGS3------------+", line, j + 32);
    prt("fe cnn t      stdrmsiiii d ab   ", ++line, j + 32);
    prt("aa aoomywhs lleeieihgggg rtgl   ", ++line, j + 32);
    prt("uu utmacaih eielgggonnnnaaere   ", ++line, j + 32);
    prt("rr reanurdo vtieeehtrrrrcilas   ", ++line, j + 32);
    prt("aa algarnew ienpsntsaefctnevs   ", ++line, j + 32);
    prt_binary(get_seq_32bits(flags, 32 * 2), ++line, j + 32);

    prt("+------------FLAGS4------------+", ++line, j + 32);
    prt("KILL....ESP.........            ", ++line, j + 32);
    prt("aeud tghaud tgdhegnu            ", ++line, j + 32);
    prt("nvneoriunneoriruvoon            ", ++line, j + 32);
    prt("iidmroamidmroagmionq            ", ++line, j + 32);
    prt("mlenclnmmenclnnnldlu            ", ++line, j + 32);
    prt_binary(get_seq_32bits(flags, 32 * 3), ++line, j + 32);
}

/*!
 * @brief 検査対象のアイテムを基準とした生成テストを行う /
 * Try to create an item again. Output some statistics.    -Bernd-
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param o_ptr 生成テストの基準となるアイテム情報の参照ポインタ
 * The statistics are correct now.  We acquire a clean grid, and then
 * repeatedly place an object in this grid, copying it into an item
 * holder, and then deleting the object.  We fiddle with the artifact
 * counter flags to prevent weirdness.  We use the items to collect
 * statistics on item creation relative to the initial item.
 */
static void wiz_statistics(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    constexpr auto prompt = "Roll for [n]ormal, [g]ood, or [e]xcellent treasure? ";
    if (o_ptr->is_fixed_artifact()) {
        o_ptr->set_fixed_artifact_generated(false);
    }

    auto rolls = 1000000;
    while (true) {
        wiz_display_item(player_ptr, o_ptr);
        const auto command = input_command(prompt);
        if (!command) {
            break;
        }

        BIT_FLAGS mode;
        std::string quality;
        if (command == 'n' || command == 'N') {
            mode = 0L;
            quality = "normal";
        } else if (command == 'g' || command == 'G') {
            mode = AM_GOOD;
            quality = "good";
        } else if (command == 'e' || command == 'E') {
            mode = AM_GOOD | AM_GREAT;
            quality = "excellent";
        } else {
            break;
        }

        constexpr auto p = "Enter number of items to roll: ";
        const auto rolls_opt = input_numerics(p, 0, MAX_INT, rolls);
        if (rolls_opt) {
            rolls = *rolls_opt;
        }

        constexpr auto q = "Rolls: {}  Correct: {}  Matches: {}  Better: {}  Worse: {}  Other: {}";
        msg_print("Creating a lot of {} items. Base level = {}.", quality, player_ptr->current_floor_ptr->dun_level);
        msg_erase();
        auto correct = 0;
        auto matches = 0;
        auto better = 0;
        auto worse = 0;
        auto other = 0;
        auto count = 0;

        // 統計のための生成がゲームの乱数を消費しないよう、生成中はゲームの進行に影響しない乱数生成器と入れ替える
        std::swap(get_game_rng(), get_external_rng());
        const auto restore_rng = util::make_finalizer([] { std::swap(get_game_rng(), get_external_rng()); });
        for (; count <= rolls; count++) {
            if ((count < 100) || (count % 100 == 0)) {
                inkey_scan = true;
                if (inkey()) {
                    flush();
                    break; // stop rolling
                }

                prt(fmt::format(q, count, correct, matches, better, worse, other), 0, 0);
                term_fresh();
            }

            auto item = make_object(player_ptr, mode);
            if (!item) {
                continue;
            }

            if (item->is_fixed_artifact()) {
                item->set_fixed_artifact_generated(false);
            }

            if (o_ptr->bi_key != item->bi_key) {
                continue;
            }

            correct++;
            const auto is_same_fixed_artifact_idx = o_ptr->is_specific_artifact(item->fa_id);
            if ((item->pval == o_ptr->pval) && (item->to_a == o_ptr->to_a) && (item->to_h == o_ptr->to_h) && (item->to_d == o_ptr->to_d) && is_same_fixed_artifact_idx) {
                matches++;
            } else if ((item->pval >= o_ptr->pval) && (item->to_a >= o_ptr->to_a) && (item->to_h >= o_ptr->to_h) && (item->to_d >= o_ptr->to_d)) {
                better++;
            } else if ((item->pval <= o_ptr->pval) && (item->to_a <= o_ptr->to_a) && (item->to_h <= o_ptr->to_h) && (item->to_d <= o_ptr->to_d)) {
                worse++;
            } else {
                other++;
            }
        }

        msg_print(q, count, correct, matches, better, worse, other);
        msg_erase();
    }

    if (o_ptr->is_fixed_artifact()) {
        o_ptr->set_fixed_artifact_generated(true);
    }
}

static tl::optional<ItemEntity> wiz_apply_magic_to_item(PlayerType *player_ptr, char command, short bi_id)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    switch (tolower(command)) {
    case 'w': { // 呪われた高級品.
        ItemEntity item(bi_id);
        ItemMagicApplier(player_ptr, &item, floor.dun_level, AM_NO_FIXED_ART | AM_GOOD | AM_GREAT | AM_CURSED).execute();
        return item;
    }
    case 'c': { // 呪われた上質.
        ItemEntity item(bi_id);
        ItemMagicApplier(player_ptr, &item, floor.dun_level, AM_NO_FIXED_ART | AM_GOOD | AM_CURSED).execute();
        return item;
    }
    case 'n': { // 普通品.
        ItemEntity item(bi_id);
        ItemMagicApplier(player_ptr, &item, floor.dun_level, AM_NO_FIXED_ART).execute();
        return item;
    }
    case 'g': { // 上質.
        ItemEntity item(bi_id);
        ItemMagicApplier(player_ptr, &item, floor.dun_level, AM_NO_FIXED_ART | AM_GOOD).execute();
        return item;
    }
    case 'e': { // 高級品.
        ItemEntity item(bi_id);
        ItemMagicApplier(player_ptr, &item, floor.dun_level, AM_NO_FIXED_ART | AM_GOOD | AM_GREAT).execute();
        return item;
    }
    case 's': { // アーティファクト.
        ItemEntity item(bi_id);
        ItemMagicApplier(player_ptr, &item, floor.dun_level, AM_GOOD | AM_GREAT | AM_SPECIAL).execute();
        if (!item.is_fixed_or_random_artifact()) {
            become_random_artifact(player_ptr, &item, false);
        }

        return item;
    }
    default:
        return tl::nullopt;
    }
}

/*!
 * @brief アイテムの質を選択して再生成する /
 * Apply magic to an item or turn it into an artifact. -Bernd-
 * @param o_ptr 再生成の対象となるアイテム情報の参照ポインタ
 */
static void wiz_reroll_item(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    if (o_ptr->is_fixed_or_random_artifact()) {
        return;
    }

    auto item = o_ptr->clone();
    auto changed = false;
    constexpr auto prompt = "[a]ccept, [w]orthless, [c]ursed, [n]ormal, [g]ood, [e]xcellent, [s]pecial? ";
    while (true) {
        wiz_display_item(player_ptr, &item);
        const auto command = input_command(prompt);
        if (!command) {
            if (item.is_fixed_artifact()) {
                item.set_fixed_artifact_generated(false);
                item.fa_id = FixedArtifactId::NONE;
            }

            changed = false;
            break;
        }

        if (command == 'A' || command == 'a') {
            changed = true;
            break;
        }

        // 今の固定アーティファクトも作り直しで選ばれうるように、生成していないことにしてから作り直す
        if (item.is_fixed_artifact()) {
            item.set_fixed_artifact_generated(false);
        }

        auto applied_item = wiz_apply_magic_to_item(player_ptr, *command, o_ptr->bi_id);
        if (!applied_item) {
            // 作り直さないキーなら、今の品のまま
            if (item.is_fixed_artifact()) {
                item.set_fixed_artifact_generated(true);
            }

            continue;
        }

        item = std::move(*applied_item);
        item.iy = o_ptr->iy;
        item.ix = o_ptr->ix;
        item.marked = o_ptr->marked;
    }

    if (!changed) {
        return;
    }

    *o_ptr = std::move(item);
}

/*!
 * @briefアイテムの基礎能力値を調整する / Tweak an item
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param o_ptr 調整するアイテムの参照ポインタ
 */
static void wiz_tweak_item(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    if (o_ptr->is_fixed_or_random_artifact()) {
        return;
    }

    const auto pval = input_numerics("Enter new 'pval' setting: ", -MAX_SHORT, MAX_SHORT, o_ptr->pval);
    if (!pval) {
        return;
    }

    o_ptr->pval = *pval;
    wiz_display_item(player_ptr, o_ptr);
    const auto bonus_ac = input_numerics("Enter new AC Bonus setting: ", -MAX_SHORT, MAX_SHORT, o_ptr->to_a);
    if (!bonus_ac) {
        return;
    }

    o_ptr->to_a = *bonus_ac;
    wiz_display_item(player_ptr, o_ptr);
    const auto bonus_hit = input_numerics("Enter new Hit Bonus setting: ", -MAX_SHORT, MAX_SHORT, o_ptr->to_h);
    if (!bonus_hit) {
        return;
    }

    o_ptr->to_h = *bonus_hit;
    wiz_display_item(player_ptr, o_ptr);
    const auto bonus_damage = input_numerics("Enter new Damage Bonus setting: ", -MAX_SHORT, MAX_SHORT, o_ptr->to_d);
    if (!bonus_damage) {
        return;
    }

    o_ptr->to_d = *bonus_damage;
    wiz_display_item(player_ptr, o_ptr);
}

/*!
 * @brief 検査対象のアイテムの数を変更する
 * @param o_ptr 変更するアイテム情報構造体の参照ポインタ
 */
static void wiz_quantity_item(ItemEntity *o_ptr)
{
    if (o_ptr->is_fixed_or_random_artifact()) {
        return;
    }

    const auto quantity = input_numerics("Quantity: ", 1, 99, o_ptr->number);
    if (!quantity) {
        return;
    }

    o_ptr->number = *quantity;
    if (o_ptr->bi_key.tval() == ItemKindType::ROD) {
        o_ptr->pval = o_ptr->pval * o_ptr->number / *quantity;
    }
}

/*!
 * @brief アイテムを弄るデバッグコマンド
 * Play with an item. Options include:
 * @details
 *   - Output statistics (via wiz_roll_item)<br>
 *   - Reroll item (via wiz_reroll_item)<br>
 *   - Change properties (via wiz_tweak_item)<br>
 *   - Change the number of items (via wiz_quantity_item)<br>
 */
void wiz_modify_item(PlayerType *player_ptr)
{
    constexpr auto q = "Play with which object? ";
    constexpr auto s = "You have nothing to play with.";
    const auto &[item, i_idx] = choose_item(player_ptr, q, s, USE_EQUIP | USE_INVEN | USE_FLOOR | IGNORE_BOTHHAND_SLOT);
    if (!item) {
        return;
    }

    screen_save();

    auto modified_item = item->clone();
    auto changed = false;
    constexpr auto prompt = "[a]ccept [s]tatistics [r]eroll [t]weak [q]uantity? ";
    while (true) {
        wiz_display_item(player_ptr, &modified_item);
        const auto command = input_command(prompt);
        if (!command) {
            changed = false;
            break;
        }

        if (command == 'A' || command == 'a') {
            changed = true;
            break;
        }

        if (command == 's' || command == 'S') {
            wiz_statistics(player_ptr, &modified_item);
        }

        if (command == 'r' || command == 'R') {
            wiz_reroll_item(player_ptr, &modified_item);
        }

        if (command == 't' || command == 'T') {
            wiz_tweak_item(player_ptr, &modified_item);
        }

        if (command == 'q' || command == 'Q') {
            wiz_quantity_item(&modified_item);
        }
    }

    screen_load();
    if (changed) {
        msg_print("Changes accepted.");

        *item = std::move(modified_item);
        auto &dur = DeferredUpdateRequests::get_instance();
        // 装備品なら、修正値・エゴ・アーティファクトの能力が変わる
        dur.request_equipment_change_updates();
        dur.request_inventory_arrangement();
        dur.request_item_lists_redrawing();
    } else {
        // 作り直しで作った固定アーティファクトは捨てるので、生成していないことにする。
        // 元の品と同じアーティファクトなら、印は元の品のものなので残す
        if (modified_item.is_fixed_artifact() && !item->is_specific_artifact(modified_item.fa_id)) {
            modified_item.set_fixed_artifact_generated(false);
        }

        msg_print("Changes ignored.");
    }
}

static std::vector<FixedArtifactId> find_wishing_fixed_artifact(std::string_view pray_chars)
{
    std::vector<FixedArtifactId> fa_ids;
    for (const auto &[fa_id, artifact] : ArtifactList::get_instance()) {
        std::string art_description = artifact.name;
#ifdef JP
        const auto item_name = artifact.build_full_name();
        constexpr std::string_view open_quote = "『";
        constexpr std::string_view close_quote = "』";
        constexpr std::string_view particle_no = "の";
        if (art_description.starts_with(open_quote)) {
            art_description = art_description.substr(open_quote.length());
            if (art_description.ends_with(close_quote)) {
                art_description = art_description.substr(0, art_description.length() - close_quote.length());
            }
        } else if (art_description.ends_with(particle_no)) {
            art_description = art_description.substr(0, art_description.length() - particle_no.length());
        }
#else
        const auto item_name = str_tolower(artifact.build_full_name());
        if (art_description.starts_with('\'')) {
            art_description = art_description.substr(1);
            const auto find_pos = art_description.find('\'');
            if (find_pos != std::string::npos) {
                art_description = art_description.substr(0, find_pos);
            }
        } else {
            constexpr std::string_view of_space = "of ";
            if (art_description.starts_with(of_space)) {
                art_description = art_description.substr(of_space.length());
            }
        }

        // 願いの先頭の「the 」は取り除いてから照合するので、「of the Rohirrim」などの「the 」も除く
        art_description = str_tolower(art_description);
        constexpr std::string_view the_space = "the ";
        if (art_description.starts_with(the_space)) {
            art_description = art_description.substr(the_space.length());
        }
#endif
        //!< 先頭の「★」(日本語)、「The 」(英語)を除去する.
        constexpr std::string_view full_name_prefix = _("★", "The ");
        const auto match_name = item_name.substr(full_name_prefix.length());
        if (cheat_xtra) {
            msg_print("Matching artifact No.{} {}({})", enum2i(fa_id), art_description.data(), match_name.data());
        }

        std::vector<std::string> candidates = { match_name, artifact.name, art_description };
        for (const auto &candidate : candidates) {
            if (pray_chars == candidate) {
                fa_ids.push_back(fa_id);
            }
        }
    }

    return fa_ids;
}

/*!
 * @brief オブジェクトの装備スロットがエゴが有効なスロットかどうか判定
 */
static int is_slot_able_to_be_ego(PlayerType *player_ptr, ItemEntity *o_ptr)
{
    const auto slot = wield_slot(player_ptr, *o_ptr);
    if (slot > -1) {
        return slot;
    }

    if (o_ptr->is_ammo()) {
        return INVEN_AMMO;
    }

    return -1;
}

/*!
 * @brief 願いの 1 文字が空白かを判定する
 * @param ch 1 文字 (多バイト文字は文字全体)
 * @return 半角の空白・タブ (日本語版は全角空白も) なら true
 */
static bool is_wish_space(std::string_view ch)
{
#ifdef JP
    if (ch == "　") {
        return true;
    }
#endif
    return (ch == " ") || (ch == "\t");
}

/*!
 * @brief 願いの文字列の左端の空白を取り除く
 * @param str 願いの文字列
 * @return 左端の空白 (日本語版は全角空白も) を取り除いた文字列
 */
static std::string ltrim_wish(std::string_view str)
{
    size_t pos = 0;
    while (pos < str.length()) {
        const auto len = mb_char_length_at(str, pos);
        if (!is_wish_space(str.substr(pos, len))) {
            break;
        }

        pos += len;
    }

    return std::string(str.substr(pos));
}

/*!
 * @brief 願いの文字列の右端の空白を取り除く
 * @param str 願いの文字列
 * @return 右端の空白 (日本語版は全角空白も) を取り除いた文字列
 * @details 多バイト文字の後続のバイトと続く 1 バイト文字を全角空白と取り違えないよう、文字の境界を先頭からたどる
 */
static std::string rtrim_wish(std::string_view str)
{
    size_t end = 0;
    for (size_t pos = 0; pos < str.length();) {
        const auto len = mb_char_length_at(str, pos);
        if (!is_wish_space(str.substr(pos, len))) {
            end = pos + len;
        }

        pos += len;
    }

    return std::string(str.substr(0, end));
}

/*!
 * @brief 願ったが消えてしまった場合のメッセージ
 */
static void wishing_puff_of_smoke(void)
{
    msg_print(_("何かが足下に転がってきたが、煙のように消えてしまった。",
        "You feel something roll beneath your feet, but it disappears in a puff of smoke!"));
}

/*!
 * @brief 願ったが消えてしまった場合のメッセージ
 * @param player_ptr 願ったプレイヤー情報への参照ポインタ
 * @param prob ★などを願った場合の生成確率
 * @param art_ok アーティファクトの生成を許すならTRUE
 * @param ego_ok エゴの生成を許すならTRUE
 * @param confirm 願わない場合に確認するかどうか
 * @return 願った結果
 */
WishResultType do_cmd_wishing(PlayerType *player_ptr, int prob, bool allow_art, bool allow_ego, bool confirm)
{
    constexpr auto fixed_expressions = std::to_array({
#ifdef JP
        "燃えない",
        "錆びない",
        "腐食しない",
        "安定した",
#else
        "rotproof",
        "fireproof",
        "rustproof",
        "erodeproof",
        "corrodeproof",
        "fixed",
#endif
    });

    auto wish_art = false;
    auto wish_randart = false;
    auto wish_ego = false;
    auto exam_base = true;
    auto ok_art = evaluate_percent(prob);
    auto ok_ego = evaluate_percent(50 + prob);
    auto must = prob < 0;
    auto blessed = false;
    auto blessed_evil = false;
    auto fixed = false;

    std::string pray;
    while (true) {
        const auto pray_opt = input_string(_("何をお望み？ ", "For what do you wish?"), MAX_NLEN);
        if (pray_opt) {
            pray = *pray_opt;
            break;
        }

        if (confirm) {
            if (!input_check(_("何も願いません。本当によろしいですか？", "Do you wish nothing, really? "))) {
                continue;
            }
        }

        return WishResultType::NOTHING;
    }

#ifndef JP
    pray = str_tolower(pray);
#endif

    auto pray_chars = ltrim_wish(pray);

    // 先頭が prefix なら取り除いて、続く空白も読み飛ばす
    const auto consume_prefix = [&pray_chars](std::string_view prefix) {
        if (!pray_chars.starts_with(prefix)) {
            return false;
        }

        pray_chars = ltrim_wish(std::string_view(pray_chars).substr(prefix.length()));
        return true;
    };

#ifndef JP
    if (!consume_prefix("a ")) {
        consume_prefix("an ");
    }
#endif

    // 末尾の空白は冠詞を調べた後に取る (先に取ると「a  」が冠詞でなく「a」という名前になる)
    pray_chars = rtrim_wish(pray_chars);

    if (consume_prefix(_("邪神に祝福された", "unholy"))) {
        blessed_evil = true;
    } else if (consume_prefix(_("祝福された", "blessed"))) {
        blessed = true;
    }

    for (const auto &expression : fixed_expressions) {
        if (consume_prefix(expression)) {
            fixed = true;
            break;
        }
    }

#ifdef JP
    if (consume_prefix("★")) {
        wish_art = true;
        exam_base = false;
    } else
#endif

        if (consume_prefix(_("☆", "the "))) {
        wish_art = true;
        wish_randart = true;
    }

    /* wishing random ego ? */
    else if (consume_prefix(_("高級な", "excellent"))) {
        wish_ego = true;
    }

    if (pray_chars.empty()) {
        msg_print(_("名前がない！", "What?"));
        return WishResultType::NOTHING;
    }

    if (!allow_art && wish_art) {
        msg_print(_("アーティファクトは願えない!", "You can not wish artifacts!"));
        return WishResultType::NOTHING;
    }

    if (cheat_xtra) {
        msg_print("Wishing {}....", str_trim(pray));
    }

    std::vector<short> baseitem_ids;
    std::vector<EgoType> ego_ids;
    if (exam_base) {
        auto max_len = 0;
        const auto &baseitems = BaseitemList::get_instance();
        // ベースアイテムの照合用なので、モンスター種族が未設定の人形・像・死体類は種族名を省いて記述する
        constexpr auto mode = OD_OMIT_PREFIX | OD_NAME_ONLY | OD_STORE | OD_OMIT_MONRACE;
        for (short bi_id : baseitems.collect_valid_bi_ids()) {
            ItemEntity item(bi_id);
#ifdef JP
            const auto item_name = describe_flavor(player_ptr, item, mode);
#else
            const auto item_name = str_tolower(describe_flavor(player_ptr, item, mode));
#endif
            if (cheat_xtra) {
                msg_print("Matching object No.{} {}", bi_id, item_name);
            }

            const int len = item_name.length();
            if (str_find(pray_chars, item_name)) {
                if (len > max_len) {
                    baseitem_ids.clear();
                    max_len = len;
                }

                if (len == max_len) {
                    baseitem_ids.push_back(bi_id);
                }
            }
        }

        if (allow_ego && baseitem_ids.size() == 1) {
            ItemEntity item(baseitem_ids.back());
            for (const auto &[e_idx, ego] : egos_info) {
                if (ego.idx == EgoType::NONE || ego.name.empty()) {
                    continue;
                }

#ifdef JP
                const auto &item_name = ego.name;
#else
                const auto item_name = str_tolower(ego.name);
#endif
                if (cheat_xtra) {
                    msg_print("matching ego no.{} {}...", enum2i(ego.idx), item_name);
                }

                if (str_find(pray_chars, item_name)) {
                    if (is_slot_able_to_be_ego(player_ptr, &item) != ego.slot) {
                        continue;
                    }

                    ego_ids.push_back(ego.idx);
                }
            }
        }
    }

    const auto wishing_fa_ids = allow_art ? find_wishing_fixed_artifact(pray_chars) : std::vector<FixedArtifactId>{};
    if (AngbandWorld::get_instance().wizard && ((wishing_fa_ids.size() > 1) || (ego_ids.size() > 1))) {
        msg_print(_("候補が多すぎる！", "Too many matches!"));
        return WishResultType::FAIL;
    }

    const auto &artifact_records = ArtifactRecords::get_instance();
    if (!wishing_fa_ids.empty()) {
        const auto wishing_fa_id = *wishing_fa_ids.begin();
        if (must || (ok_art && !artifact_records.get_generated(wishing_fa_id))) {
            (void)create_named_art(player_ptr, wishing_fa_id, player_ptr->y, player_ptr->x);
        } else {
            wishing_puff_of_smoke();
        }

        return WishResultType::ARTIFACT;
    }

    if (!allow_ego && (wish_ego || ego_ids.size() > 0)) {
        msg_print(_("エゴアイテムは願えない！", "Can not wish ego item."));
        return WishResultType::NOTHING;
    }

    if (baseitem_ids.size() == 1) {
        const auto &artifacts = ArtifactList::get_instance();
        const auto bi_id = baseitem_ids.back();
        const auto &baseitem = BaseitemList::get_instance().get_baseitem(bi_id);
        auto a_idx = FixedArtifactId::NONE;
        if (baseitem.gen_flags.has(ItemGenerationTraitType::INSTA_ART)) {
            for (const auto &[a_idx_loop, artifact_loop] : artifacts) {
                if (a_idx_loop == FixedArtifactId::NONE || artifact_loop.bi_key != baseitem.bi_key) {
                    continue;
                }

                a_idx = a_idx_loop;
                break;
            }
        }

        if (a_idx != FixedArtifactId::NONE) {
            if (must || (ok_art && !artifact_records.get_generated(a_idx))) {
                (void)create_named_art(player_ptr, a_idx, player_ptr->y, player_ptr->x);
            } else {
                wishing_puff_of_smoke();
            }

            return WishResultType::ARTIFACT;
        }

        if (wish_randart) {
            if (must || ok_art) {
                // 毎回ランダムアーティファクトを作る強さで作り、呪われたものだけ作り直す。
                // 薬などランダムアーティファクトにならない種類もあるので、回数を限って試す
                constexpr auto max_roll = 1000;
                ItemEntity item;
                auto i = 0;
                for (; i < max_roll; i++) {
                    item.generate(bi_id);
                    ItemMagicApplier(player_ptr, &item, baseitem.level, AM_GOOD | AM_GREAT | AM_SPECIAL | AM_NO_FIXED_ART).execute();
                    if (item.is_random_artifact() && !item.is_ego() && !item.is_cursed()) {
                        break;
                    }
                }

                if (i == max_roll) {
                    msg_print(_("それはランダムアーティファクトにできない！", "You can not make it a random artifact!"));
                    return WishResultType::FAIL;
                }

                drop_near(player_ptr, item, player_ptr->get_position());
            } else {
                wishing_puff_of_smoke();
            }
            return WishResultType::ARTIFACT;
        }

        WishResultType res = WishResultType::NOTHING;
        ItemEntity item;
        if (allow_ego && (wish_ego || ego_ids.size() > 0)) {
            if (must || ok_ego) {
                if (ego_ids.size() > 0) {
                    item.generate(bi_id);
                    item.ego_idx = ego_ids[0];
                    apply_ego(&item, player_ptr->current_floor_ptr->base_level);
                } else {
                    auto max_roll = 1000;
                    auto i = 0;
                    for (i = 0; i < max_roll; i++) {
                        item.generate(bi_id);
                        ItemMagicApplier(player_ptr, &item, baseitem.level, AM_GREAT | AM_NO_FIXED_ART).execute();
                        if (item.is_random_artifact()) {
                            continue;
                        }

                        if (wish_ego) {
                            break;
                        }

                        auto e_idx = EgoType::NONE;
                        for (auto e : ego_ids) {
                            if (item.ego_idx == e) {
                                e_idx = e;
                                break;
                            }
                        }

                        if (e_idx != EgoType::NONE) {
                            break;
                        }
                    }

                    if (i == max_roll) {
                        msg_print(_("失敗！もう一度願ってみてください。", "Failed! Try again."));
                        return WishResultType::FAIL;
                    }
                }
            } else {
                wishing_puff_of_smoke();
            }

            res = WishResultType::EGO;
        } else {
            for (auto i = 0; i < 100; i++) {
                item.generate(bi_id);
                ItemMagicApplier(player_ptr, &item, 0, AM_NO_FIXED_ART).execute();
                if (!item.is_cursed()) {
                    break;
                }
            }

            res = WishResultType::NORMAL;
        }

        if (blessed && wield_slot(player_ptr, item) != -1) {
            item.art_flags.set(TR_BLESSED);
        }

        if (blessed_evil && wield_slot(player_ptr, item) != -1) {
            item.art_flags.set(TR_BLESSED_EVIL);
        }

        if (fixed && wield_slot(player_ptr, item) != -1) {
            item.art_flags.set(TR_IGNORE_ACID);
            item.art_flags.set(TR_IGNORE_FIRE);
        }

        (void)drop_near(player_ptr, item, player_ptr->get_position());
        return res;
    }

    msg_print(_("うーん、そんなものは存在しないようだ。", "Ummmm, that is not existing..."));
    return WishResultType::FAIL;
}
