/*!
 * @file mind-snatcher.cpp
 * @brief 憑依術師 (Snatcher) の処理実装
 * @details XAngband の snatch.c / mspells3.c を移植したもの。
 * 憑依術師は敵モンスターの身体を乗っ取り、その種族の能力・耐性・打撃・魔法を得る。
 * 元の身体には戻れない。魔法はモンスター魔法 (青魔法・ものまね共通の monster_powers) を使う。
 */

#include "mind/mind-snatcher.h"
#include "action/action-limited.h"
#include "core/asking-player.h"
#include "core/stuff-handler.h"
#include "dungeon/quest-completion-checker.h"
#include "floor/floor-object.h"
#include "game-option/disturbance-options.h"
#include "game-option/input-options.h"
#include "game-option/text-display-options.h"
#include "grid/grid.h"
#include "inventory/inventory-object.h"
#include "inventory/inventory-slot-types.h"
#include "io/input-context.h"
#include "io/input-key-requester.h"
#include "io/write-diary.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "monster-floor/monster-remover.h"
#include "monster-race/race-ability-flags.h"
#include "monster-race/race-ability-mask.h"
#include "monster-attack/monster-attack-table.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "monster/monster-flag-types.h"
#include "mspell/monster-power-table.h"
#include "blue-magic/blue-magic-caster.h"
#include "player-base/player-class.h"
#include "player-info/class-info.h"
#include "player-info/snatcher-data-type.h"
#include "player-status/player-energy.h"
#include "player/player-damage.h"
#include "player/player-status-flags.h"
#include "player/player-status-table.h"
#include "player/player-status.h"
#include "realm/realm-types.h"
#include "spell/spell-info.h"
#include "spell/spells-status.h"
#include "status/bad-status-setter.h"
#include "status/base-status.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "timed-effect/timed-effects.h"
#include "util/enum-converter.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <algorithm>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <vector>

namespace {

/*! 憑依先のシンボル文字ごとの装備可否 */
struct SnatcherWieldTable {
    char symbol;
    std::array<bool, INVEN_TOTAL - INVEN_MAIN_HAND> can_wield;
};

/*! 憑依先のシンボル文字ごとの装備可否 (武器 盾 弓 左指 右指 首 光源 鎧 上着 兜 手 靴の順) */
constexpr SnatcherWieldTable SNATCHER_WIELD_TABLE[] = {
    { 'b', { 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0 } },
    { 'd', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'f', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'g', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'h', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'k', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'n', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0 } },
    { 'o', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'p', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'q', { 0, 0, 0, 1, 1, 0, 1, 0, 0, 0, 0, 0 } },
    { 'r', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 's', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 't', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'u', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'y', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'z', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'A', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1 } },
    { 'B', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'C', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'D', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'H', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'L', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'M', { 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0 } },
    { 'O', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'P', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'R', { 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0 } },
    { 'T', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'U', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1 } },
    { 'V', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'W', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'X', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'Y', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'Z', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
};

/*! 憑依先のシンボル文字ごとの能力補正 */
constexpr SnatcherSymbolBonus SNATCHER_SYMBOL_BONUS_TABLE[] = {
    { 'b', { -4, -2, -2, 2, -2, -1 }, -20, 0, 0, 8, 0, 30, -10, -20, 9, 0 },
    { 'd', { 4, -2, -3, 4, 4, -1 }, -8, 0, 5, -1, 0, 0, 15, -10, 5, 8 },
    { 'e', { -2, 2, -4, -2, -2, -4 }, -20, 0, 15, 5, 20, 10, -20, -20, 7, 2 },
    { 'f', { 1, -2, -2, 3, 2, 2 }, -5, 0, 0, 4, 20, 10, 15, -20, 7, 2 },
    { 'g', { 4, -5, -5, -2, 4, -2 }, -5, -5, 6, -3, -1, 0, 20, 0, 0, 5 },
    { 'h', { -1, 1, 1, 1, -1, 2 }, 5, 6, 4, 1, 8, 2, -5, 10, 2, 0 },
    { 'k', { -1, -1, -1, 2, 1, -1 }, -2, -3, -1, -1, 1, -2, 10, -8, 1, 0 },
    { 'n', { 2, 0, 1, 2, 3, -1 }, 0, 3, 5, 0, 0, 2, 10, 0, 2, 2 },
    { 'o', { 2, -2, -1, 1, 2, -2 }, -1, -2, -1, -1, 0, -3, 12, -5, 3, 0 },
    { 'p', { 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'q', { 4, -3, -3, 4, 4, -1 }, -10, 0, 0, 0, 0, 0, 15, 0, 2, 3 },
    { 'r', { -2, -1, -1, 2, -2, -2 }, 2, -3, -3, 2, 5, 5, 0, 0, 5, 0 },
    { 's', { 0, 0, 0, 0, 0, -5 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 't', { -1, -1, -1, -1, -1, -1 }, -1, -1, -1, -1, -1, -1, -5, -5, 0, -1 },
    { 'u', { 0, 2, -1, 2, 1, -2 }, -3, 2, -1, 0, -1, 0, 5, 0, 3, 3 },
    { 'y', { -4, 1, 1, 2, -2, -4 }, 2, 4, 6, 2, 5, 5, -5, -5, 3, -2 },
    { 'z', { 0, 0, 0, 0, 0, -5 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'A', { 2, 2, 4, 2, 2, 4 }, 0, 12, 8, 2, 2, 1, 10, 10, 5, 0 },
    { 'B', { 1, -1, -1, 1, 2, 0 }, -20, 3, 5, 3, 0, 15, 10, -20, 7, 2 },
    { 'C', { 2, -2, -2, 4, 4, 0 }, -8, 0, 0, 3, 10, 15, 20, -20, 7, 2 },
    { 'D', { 8, -1, -2, 8, 8, -2 }, -10, 5, 10, -2, 0, 5, 30, -10, 5, 10 },
    { 'H', { 4, -2, -1, -2, 4, -3 }, -8, -5, 5, 1, 0, 5, 20, -10, 3, 3 },
    { 'J', { 0, -2, -2, 0, 0, -3 }, -8, 0, 5, 3, 0, 5, 5, 0, 5, 0 },
    { 'L', { -3, 4, -2, 1, -2, -2 }, 0, 10, 10, 2, 2, 0, -8, 0, 0, -1 },
    { 'M', { 6, -4, -3, -2, 6, -5 }, -8, -5, 0, -2, 10, 10, 25, -10, 3, 8 },
    { 'O', { 3, -2, -1, -1, 2, -2 }, -3, -3, -3, -2, -1, -5, 20, 0, 3, 3 },
    { 'P', { 4, -2, -2, -2, 3, -3 }, -5, -5, -5, -3, -1, -5, 25, 5, 3, 5 },
    { 'R', { 2, -3, -3, -2, 2, -3 }, -8, -8, -8, 0, -1, -5, 25, -10, 3, 0 },
    { 'T', { 5, -4, -2, -3, 4, -5 }, -5, -8, -8, -5, -1, -5, 20, -10, 3, 5 },
    { 'U', { 2, 2, -5, 2, 4, -5 }, -3, 12, 15, -2, 1, -2, 20, 0, 3, 5 },
    { 'V', { 3, 3, -2, -1, 1, 2 }, 4, 8, 6, 4, 1, -2, 5, 0, 5, 0 },
    { 'W', { -1, 3, 0, 1, 2, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0 },
    { 'X', { 4, -2, -2, -2, 4, -2 }, -8, -3, 8, 0, 0, 0, 15, -10, 3, 3 },
    { 'Y', { 3, -1, -1, 0, 2, -1 }, -3, -1, -2, -1, 0, 0, 10, -5, 3, 2 },
    { 'Z', { 2, -2, -2, 2, 4, 0 }, -8, 0, 10, 3, 10, 15, 20, -20, 7, 5 },
};

/*! 憑依できない種族のシンボル文字 (j: 無機物, l: 水棲, s: 骸骨, z: ゾンビ, G: 幽霊, W: レイス) */
constexpr std::string_view UNSNATCHABLE_SYMBOLS = "jlszGW";

constexpr auto SNATCHER_MAX_LEVEL_LIMIT = 50;

/*!
 * @brief 憑依術師の職業固有データを取得する
 * @return 職業固有データ。憑依術師でない場合は nullptr
 */
std::shared_ptr<SnatcherData> get_snatcher_data(PlayerType *player_ptr)
{
    return PlayerClass(player_ptr).get_specific_data<SnatcherData>();
}

/*!
 * @brief 憑依術師用の魔法の失敗率を計算する
 * @details 青魔法の失敗率計算 (calculate_blue_magic_failure_probability) と同じ式だが、
 * XAngband に倣い、魔法ごとに定められた能力値 (use_stat) を使う。
 */
int calc_snatcher_spell_fail(PlayerType *player_ptr, const monster_power &mp, int need_mana)
{
    auto chance = mp.fail;
    if (player_ptr->lev > mp.level) {
        chance -= 3 * (player_ptr->lev - mp.level);
    } else {
        chance += (mp.level - player_ptr->lev);
    }

    const auto stat_index = player_ptr->stat_index[mp.use_stat];
    chance -= 3 * (adj_mag_stat[stat_index] - 1);
    chance = mod_spell_chance_1(player_ptr, chance);
    if (need_mana > player_ptr->csp) {
        chance += 5 * (need_mana - player_ptr->csp);
    }

    const PERCENTAGE minfail = adj_mag_fail[stat_index];
    if (chance < minfail) {
        chance = minfail;
    }

    chance += player_ptr->effects()->stun().get_magic_chance_penalty();
    if (chance > 95) {
        chance = 95;
    }

    return mod_spell_chance_2(player_ptr, chance);
}

/*!
 * @brief 憑依術師用の魔法の消費MPを計算する
 * @details ブレス系は現在HPに応じて消費MPが変化する (XAngband の monster_cost の linear)。
 */
int calc_snatcher_spell_cost(PlayerType *player_ptr, MonsterAbilityType spell, const monster_power &mp)
{
    auto need_mana = mod_need_mana(player_ptr, mp.smana, 0, RealmType::NONE);
    if (RF_ABILITY_BREATH_MASK.has(spell)) {
        const auto frac = (player_ptr->chp < 500) ? (300 + player_ptr->chp) : 800;
        need_mana = need_mana * frac / 800;
    }

    return std::max(need_mana, 1);
}

/*!
 * @brief 現在の身体で使える魔法の一覧を作る
 */
std::vector<MonsterAbilityType> list_snatcher_spells(PlayerType *player_ptr)
{
    const auto &monrace = get_snatcher_monrace(player_ptr);
    std::vector<MonsterAbilityType> spells;
    for (const auto &[spell, power] : monster_powers) {
        if (monrace.ability_flags.has(spell)) {
            spells.push_back(spell);
        }
    }

    return spells;
}

constexpr auto SPELL_LIST_PAGE_SIZE = 20;

void show_snatcher_spell_list(PlayerType *player_ptr, const std::vector<MonsterAbilityType> &spells, int page)
{
    constexpr TERM_LEN y_base = 1;
    constexpr TERM_LEN x_base = 14;
    const auto max_page = (static_cast<int>(spells.size()) + SPELL_LIST_PAGE_SIZE - 1) / SPELL_LIST_PAGE_SIZE;
    for (TERM_LEN y = y_base; y < y_base + SPELL_LIST_PAGE_SIZE + 2; ++y) {
        prt("", y, x_base);
    }

    put_str(_("名前", "Name"), y_base, x_base + 5);
    put_str(_("Lv  MP 失率", "Lv  SP Fail"), y_base, x_base + 32);
    if (max_page > 1) {
        constexpr auto page_fmt = _("頁 {}/{}", "Page {}/{}");
        put_str(fmt::format(page_fmt, page + 1, max_page), y_base, x_base + 50);
    }

    const auto begin = page * SPELL_LIST_PAGE_SIZE;
    const auto end = std::min(begin + SPELL_LIST_PAGE_SIZE, static_cast<int>(spells.size()));
    auto row = y_base + 1;
    for (auto i = begin; i < end; ++i, ++row) {
        const auto &mp = monster_powers.at(spells[i]);
        const auto need_mana = calc_snatcher_spell_cost(player_ptr, spells[i], mp);
        const auto chance = calc_snatcher_spell_fail(player_ptr, mp, need_mana);
        const auto line = fmt::format("  {}) {:<26} {:2} {:3} {:3}%", I2A(i - begin), mp.name, mp.level, need_mana, chance);
        prt(line, row, x_base);
    }
}

/*!
 * @brief 唱える魔法を記号により選択する
 * @return 選択した魔法。キャンセルした場合は tl::nullopt
 */
tl::optional<MonsterAbilityType> select_snatcher_spell(PlayerType *player_ptr, const std::vector<MonsterAbilityType> &spells)
{
    const auto max_page = (static_cast<int>(spells.size()) + SPELL_LIST_PAGE_SIZE - 1) / SPELL_LIST_PAGE_SIZE;
    auto page = 0;
    auto show_list = false;
    auto first_show_list = always_show_list;
    tl::optional<MonsterAbilityType> selected_spell;
    while (!selected_spell) {
        const auto page_count = std::min(SPELL_LIST_PAGE_SIZE, static_cast<int>(spells.size()) - page * SPELL_LIST_PAGE_SIZE);
        const auto first_label = I2A(0);
        const auto last_label = I2A(page_count - 1);
        constexpr auto prompt_fmt = _("({}-{}, '*'で頁送り, ESC) どの呪文を唱えますか？", "({}-{}, *=Next page, ESC=exit) Use which spell? ");
        const auto prompt = fmt::format(prompt_fmt, first_label, last_label);
        auto choice = '\0';
        if (!first_show_list) {
            const auto choice_opt = input_spell_choice(prompt, { .first_label = first_label, .last_label = last_label, .list = show_list });
            if (!choice_opt) {
                break;
            }

            choice = *choice_opt;
        }

        if (first_show_list || (choice == '?')) {
            first_show_list = false;
            show_list = !show_list;
            if (show_list) {
                page = 0;
                screen_save();
                show_snatcher_spell_list(player_ptr, spells, page);
            } else {
                screen_load();
            }

            continue;
        }

        if ((choice == ' ') || (choice == '*')) {
            if (!show_list) {
                show_list = true;
                page = 0;
                screen_save();
                show_snatcher_spell_list(player_ptr, spells, page);
                continue;
            }

            page = (page + 1 >= max_page) ? 0 : page + 1;
            screen_load();
            screen_save();
            show_snatcher_spell_list(player_ptr, spells, page);
            continue;
        }

        const auto confirm = isupper(choice) != 0;
        const uint index = A2I(static_cast<char>(tolower(choice)));
        if (index >= static_cast<uint>(page_count)) {
            bell();
            continue;
        }

        const auto spell = spells[page * SPELL_LIST_PAGE_SIZE + index];
        constexpr auto confirm_fmt = _("{}の呪文を唱えますか？", "Use {}? ");
        if (confirm && !input_check(fmt::format(confirm_fmt, monster_powers.at(spell).name))) {
            continue;
        }

        selected_spell = spell;
    }

    if (show_list) {
        screen_load();
    }

    return selected_spell;
}

/*!
 * @brief 憑依の際に、元の身体の持ち物をすべて足元に落とす
 * @param pos 元の身体の位置
 */
void drop_all_items_by_body_snatch(PlayerType *player_ptr, const Pos2D &pos)
{
    for (int i = INVEN_TOTAL - 1; i >= 0; i--) {
        const auto &item = *player_ptr->inventory[i];
        if (!item.is_valid()) {
            continue;
        }

        auto drop_item = item.clone();
        (void)drop_near(player_ptr, drop_item, pos);
        const auto slot = static_cast<INVENTORY_IDX>(i);
        inven_item_increase(player_ptr, slot, -drop_item.number);
        inven_item_optimize(player_ptr, slot);
    }

    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::EQUIPPY);
}

/*!
 * @brief 憑依したモンスター種族について、思い出を最大限に埋める
 */
void learn_snatched_monrace(MonraceDefinition &monrace)
{
    monrace.r_wake = monrace.r_ignore = MAX_UCHAR;
    for (auto i = 0; i < MAX_NUM_BLOWS; i++) {
        if (monrace.blows[i].effect != RaceBlowEffectType::NONE || monrace.blows[i].method != RaceBlowMethodType::NONE) {
            monrace.r_blows[i] = MAX_UCHAR;
        }
    }

    monrace.r_cast_spell = MAX_UCHAR;
    monrace.r_ability_flags = monrace.ability_flags;
    monrace.r_aura_flags = monrace.aura_flags;
    monrace.r_behavior_flags = monrace.behavior_flags;
    monrace.r_kind_flags = monrace.kind_flags;
    monrace.r_resistance_flags = monrace.resistance_flags;
    monrace.r_drop_flags = monrace.drop_flags;
    monrace.r_feature_flags = monrace.feature_flags;
    monrace.r_special_flags = monrace.special_flags;
    monrace.r_misc_flags = monrace.misc_flags;
}

}

/*!
 * @brief プレイヤーが憑依術師かどうかを返す
 */
bool is_snatcher(PlayerType *player_ptr)
{
    return PlayerClass(player_ptr).equals(PlayerClassType::SNATCHER);
}

/*!
 * @brief 憑依術師が現在憑依している身体のモンスター種族を返す
 * @details 職業固有データが無い、または種族定義に登録されていないIDの場合は、初期の身体 (見習戦士) を返す
 */
const MonraceDefinition &get_snatcher_monrace(PlayerType *player_ptr)
{
    auto monrace_id = i2enum<MonraceId>(SNATCHER_FIRST_MONRACE_ID);
    auto &monraces = MonraceList::get_instance();
    const auto snatcher_data = get_snatcher_data(player_ptr);
    if (snatcher_data && MonraceList::is_valid(snatcher_data->monrace_id) && monraces.contains(snatcher_data->monrace_id)) {
        monrace_id = snatcher_data->monrace_id;
    }

    return monraces.get_monrace(monrace_id);
}

/*!
 * @brief モンスターのシンボル文字に対応する能力補正を探す
 * @return 補正テーブルの該当行。無ければ nullptr
 */
const SnatcherSymbolBonus *find_snatcher_symbol_bonus(const MonraceDefinition &monrace)
{
    for (const auto &bonus : SNATCHER_SYMBOL_BONUS_TABLE) {
        if (bonus.symbol == monrace.symbol_definition.character) {
            return &bonus;
        }
    }

    return nullptr;
}

/*!
 * @brief 憑依先から得られるスキル補正を返す
 * @return 憑依術師でない場合や、補正テーブルに該当が無い場合は全て0の補正
 */
const SnatcherSymbolBonus &get_snatcher_skill_bonus(PlayerType *player_ptr)
{
    static constexpr SnatcherSymbolBonus ZERO_BONUS{};
    if (!is_snatcher(player_ptr)) {
        return ZERO_BONUS;
    }

    const auto *symbol_bonus = find_snatcher_symbol_bonus(get_snatcher_monrace(player_ptr));
    return symbol_bonus ? *symbol_bonus : ZERO_BONUS;
}

/*!
 * @brief 憑依術師の身体を指定のモンスター種族に差し替える (ヒットダイスの再計算は行わない)
 */
void set_snatcher_monrace(PlayerType *player_ptr, MonraceId monrace_id)
{
    const auto snatcher_data = get_snatcher_data(player_ptr);
    if (snatcher_data) {
        snatcher_data->monrace_id = monrace_id;
    }
}

/*!
 * @brief 現在の身体で到達できる最大レベルを返す
 */
int get_snatcher_max_level(PlayerType *player_ptr)
{
    return std::min(SNATCHER_MAX_LEVEL_LIMIT, static_cast<int>(get_snatcher_monrace(player_ptr).level) + 10);
}

/*!
 * @brief 憑依術師が現在の身体のレベル上限に達しているかを返す
 */
bool is_snatcher_level_capped(PlayerType *player_ptr)
{
    return is_snatcher(player_ptr) && (player_ptr->lev >= get_snatcher_max_level(player_ptr));
}

/*!
 * @brief 現在の身体で指定した装備スロットに装備できるかを返す
 * @param slot 装備スロット (INVEN_MAIN_HAND 以上)
 */
bool can_snatcher_wield(PlayerType *player_ptr, int slot)
{
    if (slot == INVEN_LITE) {
        return true;
    }

    if ((slot < INVEN_MAIN_HAND) || (slot >= INVEN_TOTAL)) {
        return false;
    }

    const auto &monrace = get_snatcher_monrace(player_ptr);
    for (const auto &entry : SNATCHER_WIELD_TABLE) {
        if (entry.symbol == monrace.symbol_definition.character) {
            return entry.can_wield[slot - INVEN_MAIN_HAND];
        }
    }

    return false;
}

/*!
 * @brief 現在の身体で装備できない部位の数を返す
 * @return 憑依術師でなければ 0
 */
int count_snatcher_unwieldable_slots(PlayerType *player_ptr)
{
    if (!is_snatcher(player_ptr)) {
        return 0;
    }

    auto count = 0;
    for (auto slot = static_cast<int>(INVEN_MAIN_HAND); slot < INVEN_TOTAL; slot++) {
        if (!can_snatcher_wield(player_ptr, slot)) {
            count++;
        }
    }

    return count;
}

/*!
 * @brief 現在の身体の耐性・能力 (耐性、反射、オーラ、浮遊、再生、光源、透明視認、維持、弱点) をプレイヤーが得られるかを返す
 * @details 人間のように全ての部位に装備できる身体では得られない。装備できない部位が1つでもあれば得られる。
 * @return 憑依術師で、装備できない部位が1つ以上ある身体なら true
 */
bool has_snatcher_resistance_traits(PlayerType *player_ptr)
{
    return count_snatcher_unwieldable_slots(player_ptr) >= 1;
}

/*!
 * @brief 現在の身体の打撃・加速・壁抜け・能力値補正をプレイヤーが得られるかを返す
 * @details 犬やドラゴンのように、装備できない部位が SNATCHER_COMBAT_TRAITS_MIN_UNWIELDABLE_SLOTS 以上ある身体でのみ得られる。
 * @return 憑依術師で、装備できない部位が一定数以上ある身体なら true
 */
bool has_snatcher_combat_traits(PlayerType *player_ptr)
{
    return count_snatcher_unwieldable_slots(player_ptr) >= SNATCHER_COMBAT_TRAITS_MIN_UNWIELDABLE_SLOTS;
}

/*!
 * @brief 現在の身体で移動できるかを返す
 */
bool can_snatcher_move(PlayerType *player_ptr)
{
    return get_snatcher_monrace(player_ptr).behavior_flags.has_not(MonsterBehaviorType::NEVER_MOVE);
}

/*!
 * @brief 憑依先モンスターの打撃で攻撃するか (武器を使わず身体で戦うか) を返す
 * @details 戦闘特性のある身体で、両手に武器を持っていない場合のみ。副手に武器があれば、その武器で攻撃する。
 */
bool uses_snatcher_body_attack(PlayerType *player_ptr)
{
    return has_snatcher_combat_traits(player_ptr) && !player_ptr->inventory[INVEN_MAIN_HAND]->is_valid() && !can_attack_with_sub_hand(player_ptr);
}

/*!
 * @brief 現在の身体が魔法 (ブレス・呪文) を使えるかを返す
 */
bool has_snatcher_spells(PlayerType *player_ptr)
{
    return get_snatcher_monrace(player_ptr).ability_flags.any();
}

/*!
 * @brief 素手 (憑依先の打撃) での攻撃回数を返す
 * @return 武器を持っている場合は 0
 */
int get_snatcher_blows(PlayerType *player_ptr)
{
    if (!uses_snatcher_body_attack(player_ptr)) {
        return 0;
    }

    const auto &monrace = get_snatcher_monrace(player_ptr);
    return std::count_if(std::begin(monrace.blows), std::end(monrace.blows), [](const auto &blow) { return blow.method != RaceBlowMethodType::NONE; });
}

/*!
 * @brief 憑依先の打撃の平均ダメージ合計を返す
 * @return 武器を持っている場合は 0
 */
int get_snatcher_average_damage(PlayerType *player_ptr)
{
    const auto blows = get_snatcher_blows(player_ptr);
    const auto &monrace = get_snatcher_monrace(player_ptr);
    auto total = 0;
    for (auto i = 0; i < blows; i++) {
        const auto &dice = monrace.blows[i].damage_dice;
        total += dice.num * (dice.sides + 1) / 2;
    }

    return total;
}

/*!
 * @brief 素手での近接命中への加算値 (レベル) を返す
 * @return 武器を持っている場合は 0
 */
int16_t get_snatcher_melee_skill_bonus(PlayerType *player_ptr)
{
    if (!uses_snatcher_body_attack(player_ptr)) {
        return 0;
    }

    return static_cast<int16_t>(player_ptr->lev);
}

/*!
 * @brief 憑依先から得られる耐性・能力のフラグを返す
 */
TrFlags get_snatcher_tr_flags(PlayerType *player_ptr)
{
    if (!has_snatcher_resistance_traits(player_ptr)) {
        return {};
    }

    const auto &monrace = get_snatcher_monrace(player_ptr);
    const auto &resist = monrace.resistance_flags;
    const auto &ability = monrace.ability_flags;
    const auto &misc = monrace.misc_flags;
    const auto &kind = monrace.kind_flags;
    TrFlags flags;

    if (resist.has(MonsterResistanceType::IMMUNE_ACID)) {
        flags.set(TR_RES_ACID);
    }
    if (resist.has(MonsterResistanceType::IMMUNE_ELEC)) {
        flags.set(TR_RES_ELEC);
    }
    if (resist.has(MonsterResistanceType::IMMUNE_FIRE)) {
        flags.set(TR_RES_FIRE);
    }
    if (resist.has(MonsterResistanceType::IMMUNE_COLD)) {
        flags.set(TR_RES_COLD);
    }
    if (resist.has(MonsterResistanceType::IMMUNE_POISON)) {
        flags.set(TR_RES_POIS);
    }
    if (resist.has(MonsterResistanceType::NO_FEAR)) {
        flags.set(TR_RES_FEAR);
    }
    if (ability.has(MonsterAbilityType::BR_LITE)) {
        flags.set(TR_RES_LITE);
    }
    if (ability.has(MonsterAbilityType::BR_DARK)) {
        flags.set(TR_RES_DARK);
    }
    if (ability.has(MonsterAbilityType::BR_SHAR)) {
        flags.set(TR_RES_SHARDS);
    }
    if (resist.has(MonsterResistanceType::NO_CONF)) {
        flags.set(TR_RES_CONF);
    }
    if (ability.has(MonsterAbilityType::BR_SOUN)) {
        flags.set(TR_RES_SOUND);
    }
    if (resist.has(MonsterResistanceType::RESIST_NETHER)) {
        flags.set(TR_RES_NETHER);
    }
    if (resist.has(MonsterResistanceType::RESIST_NEXUS)) {
        flags.set(TR_RES_NEXUS);
    }
    if (ability.has(MonsterAbilityType::BR_CHAO)) {
        flags.set(TR_RES_CHAOS);
    }
    if (resist.has(MonsterResistanceType::RESIST_DISENCHANT)) {
        flags.set(TR_RES_DISEN);
    }
    if (resist.has(MonsterResistanceType::RESIST_PLASMA)) {
        flags.set(TR_RES_FIRE);
        flags.set(TR_RES_SOUND);
    }
    if (resist.has(MonsterResistanceType::NO_STUN)) {
        flags.set(TR_RES_SOUND);
    }
    if (resist.has(MonsterResistanceType::NO_SLEEP)) {
        flags.set(TR_FREE_ACT);
    }
    if (ability.has(MonsterAbilityType::BR_TIME)) {
        flags.set(TR_HOLD_EXP);
    }

    // 弱点 (火炎・冷気・閃光に弱い身体は、そのダメージが2倍になる)
    if (resist.has(MonsterResistanceType::HURT_FIRE)) {
        flags.set(TR_VUL_FIRE);
    }
    if (resist.has(MonsterResistanceType::HURT_COLD)) {
        flags.set(TR_VUL_COLD);
    }
    if (resist.has(MonsterResistanceType::HURT_LITE)) {
        flags.set(TR_VUL_LITE);
    }

    if (misc.has(MonsterMiscType::REFLECTING)) {
        flags.set(TR_REFLECT);
    }
    if (misc.has(MonsterMiscType::REGENERATE)) {
        flags.set(TR_REGEN);
    }
    if (monrace.aura_flags.has(MonsterAuraType::FIRE)) {
        flags.set(TR_SH_FIRE);
    }
    if (monrace.aura_flags.has(MonsterAuraType::ELEC)) {
        flags.set(TR_SH_ELEC);
    }
    if (monrace.aura_flags.has(MonsterAuraType::COLD)) {
        flags.set(TR_SH_COLD);
    }
    if (monrace.feature_flags.has(MonsterFeatureType::CAN_FLY)) {
        flags.set(TR_LEVITATION);
    }
    if (monrace.brightness_flags.has_any_of({ MonsterBrightnessType::HAS_LITE_1, MonsterBrightnessType::SELF_LITE_1, MonsterBrightnessType::HAS_LITE_2, MonsterBrightnessType::SELF_LITE_2 })) {
        flags.set(TR_LITE_1);
    }

    if (kind.has(MonsterKindType::ORC)) {
        flags.set(TR_RES_DARK);
    }
    if (kind.has(MonsterKindType::TROLL) || kind.has(MonsterKindType::GIANT)) {
        flags.set(TR_SUST_STR);
    }
    if (kind.has(MonsterKindType::UNDEAD)) {
        flags.set(TR_RES_NETHER);
        flags.set(TR_HOLD_EXP);
    }
    if (kind.has(MonsterKindType::NONLIVING)) {
        flags.set(TR_HOLD_EXP);
    }
    if (kind.has(MonsterKindType::DEMON)) {
        flags.set(TR_SEE_INVIS);
    }

    return flags;
}

/*!
 * @brief 憑依先が指定した耐性・弱点フラグを持つかを返す (憑依術師でなければ false)
 */
bool has_snatcher_resistance_flag(PlayerType *player_ptr, MonsterResistanceType flag)
{
    return has_snatcher_resistance_traits(player_ptr) && get_snatcher_monrace(player_ptr).resistance_flags.has(flag);
}

/*!
 * @brief 憑依先が壁抜けできるかを返す (憑依術師でなければ false)
 */
bool has_snatcher_pass_wall(PlayerType *player_ptr)
{
    return has_snatcher_combat_traits(player_ptr) && get_snatcher_monrace(player_ptr).feature_flags.has(MonsterFeatureType::PASS_WALL);
}

/*!
 * @brief 憑依先が壁破壊できるかを返す (憑依術師でなければ false)
 */
bool has_snatcher_kill_wall(PlayerType *player_ptr)
{
    return has_snatcher_combat_traits(player_ptr) && get_snatcher_monrace(player_ptr).feature_flags.has(MonsterFeatureType::KILL_WALL);
}

/*!
 * @brief 憑依先から得られる能力値補正を返す
 * @param ability 能力値の種類 (A_STR 〜 A_CHR)
 * @details 打撃・加速などと同様、装備できない部位が一定数以上ある身体 (獣型) でのみ得られる。
 */
int16_t get_snatcher_stat_bonus(PlayerType *player_ptr, int ability)
{
    if (!has_snatcher_combat_traits(player_ptr)) {
        return 0;
    }

    const auto &monrace = get_snatcher_monrace(player_ptr);
    const auto &behavior = monrace.behavior_flags;
    const auto &misc = monrace.misc_flags;
    int16_t bonus = 0;
    switch (ability) {
    case A_STR:
        if (behavior.has(MonsterBehaviorType::BASH_DOOR)) {
            bonus += 1;
        }
        if (behavior.has(MonsterBehaviorType::KILL_BODY)) {
            bonus += 2;
        }
        break;
    case A_INT:
    case A_WIS:
        if (behavior.has(MonsterBehaviorType::STUPID)) {
            bonus -= 4;
        }
        if (behavior.has(MonsterBehaviorType::SMART)) {
            bonus += 4;
        }
        if (misc.has(MonsterMiscType::POWERFUL)) {
            bonus += 2;
        }
        break;
    case A_DEX:
        if (behavior.has(MonsterBehaviorType::OPEN_DOOR)) {
            bonus += 1;
        }
        if (behavior.has(MonsterBehaviorType::MOVE_BODY)) {
            bonus += 2;
        }
        break;
    case A_CON:
        if (monrace.ability_flags.none()) {
            bonus += 1;
        }
        break;
    case A_CHR:
        if (misc.has(MonsterMiscType::ELDRITCH_HORROR)) {
            bonus -= 10;
        }
        break;
    default:
        break;
    }

    const auto *symbol_bonus = find_snatcher_symbol_bonus(monrace);
    if (symbol_bonus) {
        bonus += symbol_bonus->stat[ability];
    }

    return bonus;
}

/*!
 * @brief 憑依先の速度から得られる加速を返す (速度差の半分)
 */
int16_t get_snatcher_speed_bonus(PlayerType *player_ptr)
{
    if (!has_snatcher_combat_traits(player_ptr)) {
        return 0;
    }

    const auto &monrace = get_snatcher_monrace(player_ptr);
    if (monrace.speed == 0) {
        return 0;
    }

    return (monrace.speed - 110) / 2;
}

/*!
 * @brief 憑依先のACから得られるACを返す
 * @details 憑依先が装備できない防具スロットの数 / 5 だけ、憑依先のACの値を得る
 */
int16_t get_snatcher_ac_bonus(PlayerType *player_ptr)
{
    const auto &monrace = get_snatcher_monrace(player_ptr);
    if (!is_snatcher(player_ptr) || (monrace.ac == 0)) {
        return 0;
    }

    auto count = 0;
    for (auto slot = static_cast<int>(INVEN_BODY); slot < INVEN_TOTAL; slot++) {
        if (!can_snatcher_wield(player_ptr, slot)) {
            count++;
        }
    }

    return static_cast<int16_t>(monrace.ac * count / 5);
}

/*!
 * @brief 憑依先から得られる赤外線視力の加算値を返す
 */
int16_t get_snatcher_infravision_bonus(PlayerType *player_ptr)
{
    const auto *symbol_bonus = find_snatcher_symbol_bonus(get_snatcher_monrace(player_ptr));
    return symbol_bonus ? symbol_bonus->infra : 0;
}

/*!
 * @brief 憑依先モンスターから得られるヒットダイスを計算する
 */
int get_snatcher_monster_hit_dice(const MonraceDefinition &monrace)
{
    const auto average_hp = monrace.hit_dice.num * (monrace.hit_dice.sides + 1) / 2;

    // デフォルトのヒットダイスは9で、HPが大きいほど増える
    auto hit_dice = 9;
    auto z = 20;
    for (auto i = 0; i < 100; i++) {
        z = (z * 99) / 67;
        if (z > average_hp) {
            hit_dice += i;
            break;
        }
    }

    // ユニークでないモンスターはヒットダイスのボーナスが大きい
    if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
        hit_dice += average_hp / 1332;
    } else {
        hit_dice += average_hp / 666;

        // 魔法を使えない場合はヒットダイス+1
        if (monrace.ability_flags.none()) {
            hit_dice += 1;
        }
    }

    const auto *symbol_bonus = find_snatcher_symbol_bonus(monrace);
    if (symbol_bonus) {
        hit_dice += symbol_bonus->mhp;
    }

    return hit_dice;
}

/*!
 * @brief 現在の身体に合わせてヒットダイスを再計算し、HPを振り直す
 */
void update_snatcher_hit_dice(PlayerType *player_ptr)
{
    player_ptr->hit_dice = Dice(1, cp_ptr->c_mhp + get_snatcher_monster_hit_dice(get_snatcher_monrace(player_ptr)));
    roll_hitdice(player_ptr, SPOP_NONE);
}

/*!
 * @brief ボディ・チェンジの消費を精算する (固定。MPがあれば全てのMP、なければHPの1/3)
 * @details 憑依で身体が変わると、MPが再計算されて消えてしまうため、必ず憑依ボルトを撃つ前に精算する。
 * 共通のレイシャルパワーの消費 (登録コストの半分〜全部をランダムに消費) は、このパワーでは使わない。
 */
void pay_snatcher_body_change_cost(PlayerType *player_ptr)
{
    if (player_ptr->csp > 0) {
        player_ptr->csp = 0;
        player_ptr->csp_frac = 0;
        DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::MP);
        return;
    }

    const auto hp_cost = player_ptr->chp / 3;
    if (hp_cost > 0) {
        take_hit(player_ptr, DAMAGE_USELIFE, hp_cost, _("過度の集中", "concentrating too hard"));
    }
}

/*!
 * @brief 憑依ボルトが命中した際の処理 (憑依の成否判定と身体の乗っ取り)
 * @param m_idx 対象モンスターの床上リストの番号
 * @return 憑依に成功したら true
 */
bool body_snatch(PlayerType *player_ptr, short m_idx)
{
    auto &floor = *player_ptr->current_floor_ptr;
    auto &monster = floor.m_list[m_idx];
    auto &monrace = monster.get_monrace();
    const auto &kind = monrace.kind_flags;
    const auto &misc = monrace.misc_flags;
    const auto is_visible = is_seen(player_ptr, monster);
    const auto m_name = monster_desc(player_ptr, monster, 0);

    // ペットには憑依できない (HPを安全に削って憑依するのを防ぐ)
    if (monster.is_pet()) {
        msg_print(_("{}はあなたのペットなので、憑依できない。", "You cannot snatch the body of your pet, {}."), m_name);
        return false;
    }

    // 憑依に抵抗するモンスター
    auto fail = kind.has(MonsterKindType::UNIQUE) && misc.has(MonsterMiscType::QUESTOR);
    fail |= misc.has(MonsterMiscType::EMPTY_MIND);
    fail |= misc.has(MonsterMiscType::WEIRD_MIND);
    fail |= kind.has(MonsterKindType::QUANTUM);
    fail |= kind.has(MonsterKindType::NONLIVING) && kind.has_not(MonsterKindType::DEMON);
    fail |= UNSNATCHABLE_SYMBOLS.find(monrace.symbol_definition.character) != std::string_view::npos;
    if (fail) {
        if (is_visible) {
            msg_print(_("{}には効果がなかった。", "{} is unaffected."), m_name);
        } else {
            msg_print(_("何者かには効果がなかった。", "It is unaffected."));
        }

        return false;
    }

    if (monster.hp > monster.maxhp / 5) {
        if (is_visible) {
            msg_print(_("もっと弱らせないと。", "You need to weaken {} more."), m_name);
        } else {
            msg_print(_("何者かには効果がなかった。", "It is unaffected."));
        }

        return false;
    }

    // 動けないモンスターへの憑依は確認する
    if (monrace.behavior_flags.has(MonsterBehaviorType::NEVER_MOVE)) {
        if (!input_check(_("このモンスターは歩けそうにない。本当に憑依しますか？", "This monster is unable to walk, maybe. Do you snatch?"))) {
            msg_print(_("身体の交換をあきらめた。", "Gives up to snatch each body."));
            return false;
        }
    }

    // 怯え・混乱しているモンスターには憑依しやすい
    auto power = player_ptr->lev * 2;
    if (monster.is_fearful()) {
        power += player_ptr->lev;
    }
    if (monster.is_confused()) {
        power += player_ptr->lev;
    }

    // 対象の抵抗力。ユニークとクエストモンスターは強く抵抗する
    auto monster_power = ((monrace.level + 1) * 5 * monster.hp) / (2 * monster.maxhp);
    if (kind.has(MonsterKindType::UNIQUE) || misc.has(MonsterMiscType::QUESTOR)) {
        monster_power *= 4;
    }

    if (AngbandWorld::get_instance().wizard) {
        msg_print(_("チェンジパワー {}:{}", "Power for changing {}:{}"), power, monster_power);
    }

    if (randint1(power) < monster_power) {
        if (is_visible) {
            msg_print(_("{}の精神があなたの支配を跳ね返した。", "{} resists your control."), m_name);
        } else {
            msg_print(_("何者かには効果がなかった。", "It is unaffected."));
        }

        return false;
    }

    // 憑依成功
    auto &dur = DeferredUpdateRequests::get_instance();
    if (player_ptr->riding > 0) {
        // 騎乗したまま位置だけが変わらないよう、座標を変える前に降りる
        const auto &mount = floor.m_list[player_ptr->riding];
        msg_print(_("{}から降りた。", "You dismount from {}. "), monster_desc(player_ptr, mount, 0));
        player_ptr->dismount();
        dur.set_flag(StatusRecalculatingFlag::MONSTER_STATUSES);
        dur.request_riding_change_updates();
    }

    const auto old_pos = player_ptr->get_position();
    const auto new_pos = monster.get_position();
    const auto monrace_id = monster.get_monrace_id();
    set_snatcher_monrace(player_ptr, monrace_id);
    player_ptr->set_position(new_pos);
    lite_spot(player_ptr, new_pos);

    QuestCompletionChecker(player_ptr, monster).complete();

    // ユニークに憑依した場合、そのユニークは死んだままになる
    if (kind.has(MonsterKindType::UNIQUE) && monster.mflag2.has_not(MonsterConstantFlagType::CLONED)) {
        monrace.max_num = 0;
    }

    // ナズグルに憑依した場合も、同様に数が減る
    if (monrace.population_flags.has(MonsterPopulationType::NAZGUL)) {
        monrace.max_num--;
    }

    monrace.r_tkills++;
    delete_monster_idx(player_ptr, m_idx);

    drop_all_items_by_body_snatch(player_ptr, old_pos);
    update_snatcher_hit_dice(player_ptr);
    check_experience(player_ptr);

    msg_print(_("新たな身体を手に入れた！", "Gained new body!!"));
    msg_erase();

    learn_snatched_monrace(monrace);
    constexpr auto diary_fmt = _("{}の身体を乗っ取った。", "Snatched {}'s body.");
    exe_write_diary(floor, DiaryKind::DESCRIPTION, 0, fmt::format(diary_fmt, monrace.name.string()));

    dur.set_flags({ StatusRecalculatingFlag::BONUS, StatusRecalculatingFlag::HP, StatusRecalculatingFlag::MP, StatusRecalculatingFlag::SPELLS });
    dur.set_flags({ StatusRecalculatingFlag::VIEW, StatusRecalculatingFlag::LITE, StatusRecalculatingFlag::FLOW, StatusRecalculatingFlag::MONSTER_LITE, StatusRecalculatingFlag::DISTANCE });
    dur.set_flags({ MainWindowRedrawingFlag::MAP, MainWindowRedrawingFlag::TITLE, MainWindowRedrawingFlag::MP });
    handle_stuff(player_ptr);

    msg_print(_("元の身体は朽ち果ててしまった．．．", " Previous body rotted away..."));
    return true;
}

/*!
 * @brief 憑依術師の魔法コマンド。憑依先の身体が持つモンスター魔法・ブレスを唱える
 * @return 行動を消費したら true、キャンセルした場合は false
 */
bool do_cmd_snatcher_spell(PlayerType *player_ptr)
{
    if (!is_snatcher(player_ptr)) {
        return false;
    }

    if (!has_snatcher_spells(player_ptr)) {
        msg_print(_("この身体では呪文が使えない！", "Can not cast any spell now!"));
        return false;
    }

    if (cmd_limit_confused(player_ptr)) {
        return false;
    }

    const auto spells = list_snatcher_spells(player_ptr);
    const auto selected_spell = select_snatcher_spell(player_ptr, spells);
    if (!selected_spell) {
        return false;
    }

    const auto &mp = monster_powers.at(*selected_spell);
    const auto need_mana = calc_snatcher_spell_cost(player_ptr, *selected_spell, mp);
    if (need_mana > player_ptr->csp) {
        msg_print(_("ＭＰが足りません。", "You do not have enough mana to use this power."));
        if (!over_exert) {
            return false;
        }

        if (!input_check(_("それでも挑戦しますか? ", "Attempt it anyway? "))) {
            return false;
        }
    }

    const auto chance = calc_snatcher_spell_fail(player_ptr, mp, need_mana);
    if (evaluate_percent(chance)) {
        if (flush_failure) {
            flush();
        }

        msg_print(_("精神の集中に失敗した！", "You failed to concentrate hard enough!"));
        sound(SoundKind::FAIL);
        if (RF_ABILITY_SUMMON_MASK.has(*selected_spell)) {
            cast_learned_spell(player_ptr, *selected_spell, false);
        }
    } else {
        sound(SoundKind::ZAP);
        if (!cast_learned_spell(player_ptr, *selected_spell, true)) {
            return false;
        }
    }

    PlayerEnergy(player_ptr).set_player_turn_energy(100);
    if (need_mana <= player_ptr->csp) {
        player_ptr->csp -= need_mana;
    } else {
        const auto oops = need_mana - player_ptr->csp;
        player_ptr->csp = 0;
        player_ptr->csp_frac = 0;
        msg_print(_("精神を集中しすぎて気を失ってしまった！", "You faint from the effort!"));
        (void)BadStatusSetter(player_ptr).mod_paralysis(static_cast<TIME_EFFECT>(randint1(5 * oops + 1)));
        if (one_in_(2)) {
            const auto perm = one_in_(4);
            msg_print(_("体を悪くしてしまった！", "You have damaged your health!"));
            (void)dec_stat(player_ptr, A_CON, 15 + randint1(10), perm);
        }
    }

    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(MainWindowRedrawingFlag::MP);
    dur.set_flag(SubWindowRedrawingFlag::PLAYER);
    return true;
}
