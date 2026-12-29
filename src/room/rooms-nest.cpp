#include "room/rooms-nest.h"
#include "game-option/cheat-options.h"
#include "game-option/cheat-types.h"
#include "monster-floor/monster-generator.h"
#include "monster/monster-util.h"
#include "room/pit-nest-util.h"
#include "room/space-finder.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "wizard/wizard-messages.h"
#include <algorithm>
#include <array>
#include <tl/optional.hpp>
#include <vector>

namespace {
constexpr auto NUM_NEST_MON_TYPE = 64; //! nestの種別数.

/*!
 * @brief 生成するNestの情報テーブル
 */
const std::map<NestKind, nest_pit_type> nest_types = {
    { NestKind::CLONE, { _("クローン", "clone"), MonraceHook::CLONE, PitNestHook::CLONE, 5, 3 } },
    { NestKind::JELLY, { _("ゼリー", "jelly"), MonraceHook::JELLY, PitNestHook::NONE, 5, 6 } },
    { NestKind::SYMBOL_GOOD, { _("シンボル(善)", "symbol good"), MonraceHook::GOOD, PitNestHook::SYMBOL, 25, 2 } },
    { NestKind::SYMBOL_EVIL, { _("シンボル(悪)", "symbol evil"), MonraceHook::EVIL, PitNestHook::SYMBOL, 25, 2 } },
    { NestKind::MIMIC, { _("ミミック", "mimic"), MonraceHook::MIMIC, PitNestHook::NONE, 30, 4 } },
    { NestKind::HORROR, { _("狂気", "lovecraftian"), MonraceHook::HORROR, PitNestHook::NONE, 70, 2 } },
    { NestKind::KENNEL, { _("犬小屋", "kennel"), MonraceHook::KENNEL, PitNestHook::NONE, 45, 4 } },
    { NestKind::ANIMAL, { _("動物園", "animal"), MonraceHook::ANIMAL, PitNestHook::NONE, 35, 5 } },
    { NestKind::CHAPEL, { _("教会", "chapel"), MonraceHook::CHAPEL, PitNestHook::NONE, 75, 4 } },
    { NestKind::UNDEAD, { _("アンデッド", "undead"), MonraceHook::UNDEAD, PitNestHook::NONE, 75, 5 } },
};

tl::optional<std::array<NestMonsterInfo, NUM_NEST_MON_TYPE>> pick_nest_monraces(const FloorType &floor, MonsterEntity &align)
{
    std::array<NestMonsterInfo, NUM_NEST_MON_TYPE> nest_mon_info_list{};
    const auto &monraces = MonraceList::get_instance();
    for (auto &nest_mon_info : nest_mon_info_list) {
        const auto monrace_id = select_pit_nest_monrace_id(floor, align, 11);
        if (!monrace_id) {
            return tl::nullopt;
        }

        const auto &monrace = monraces.get_monrace(*monrace_id);
        if (monrace.kind_flags.has(MonsterKindType::EVIL)) {
            align.sub_align |= SUB_ALIGN_EVIL;
        }

        if (monrace.kind_flags.has(MonsterKindType::GOOD)) {
            align.sub_align |= SUB_ALIGN_GOOD;
        }

        nest_mon_info.monrace_id = *monrace_id;
    }

    return nest_mon_info_list;
}

void place_monsters_in_nest(PlayerType *player_ptr, const Pos2D &center, std::array<NestMonsterInfo, NUM_NEST_MON_TYPE> &nest_mon_info_list)
{
    for (const auto &pos : Rect2D(center, Pos2DVec(2, 9))) {
        auto &nest_mon_info = rand_choice(nest_mon_info_list);
        (void)place_specific_monster(player_ptr, pos.y, pos.x, nest_mon_info.monrace_id, 0L);
        nest_mon_info.used = true;
    }
}

void output_debug_nest(FloorType &floor, std::array<NestMonsterInfo, NUM_NEST_MON_TYPE> &nest_mon_info_list)
{
    if (!cheat_room) {
        return;
    }

    std::stable_sort(nest_mon_info_list.begin(), nest_mon_info_list.end(),
        [](const auto &x, const auto &y) { return x.order_nest(y); });
    for (auto i = 0; i < NUM_NEST_MON_TYPE; i++) {
        const auto &nest_mon_info = nest_mon_info_list[i];
        const auto &next_nest_mon_info = nest_mon_info_list[i + 1];
        if (!nest_mon_info.used) {
            return;
        }

        for (; i < NUM_NEST_MON_TYPE - 1; i++) {
            if (nest_mon_info.monrace_id != next_nest_mon_info.monrace_id) {
                break;
            }

            if (!next_nest_mon_info.used) {
                break;
            }
        }

        if (i == NUM_NEST_MON_TYPE) {
            return;
        }

        constexpr auto fmt_nest_num = _("Nest構成モンスターNo.{}: {}", "Nest monster No.{}: {}");
        msg_print_wizard(floor, CHEAT_DUNGEON, fmt_nest_num, i, nest_mon_info.get_monrace().name);
    }
}
}

bool NestMonsterInfo::order_nest(const NestMonsterInfo &other) const
{
    if (this->used && !other.used) {
        return true;
    }

    if (!this->used && other.used) {
        return false;
    }

    const auto &monrace1 = this->get_monrace();
    const auto &monrace2 = other.get_monrace();
    const auto order_level = monrace2.order_level(monrace1);
    if (order_level) {
        return *order_level;
    }

    if (monrace1.mexp < monrace2.mexp) {
        return true;
    }

    if (monrace1.mexp > monrace2.mexp) {
        return false;
    }

    return this->monrace_id < other.monrace_id;
}

/*!
 * @brief nestに置くモンスターの種族定義を返す
 * @return 種族定義
 */
const MonraceDefinition &NestMonsterInfo::get_monrace() const
{
    const auto &monraces = MonraceList::get_instance();
    return monraces.get_monrace(this->monrace_id);
}

/*!
 * @brief タイプ5の部屋…nestを生成する / Type 5 -- Monster nests
 * @param player_ptr プレイヤーへの参照ポインタ
 */
bool build_type5(PlayerType *player_ptr, DungeonData *dd_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    const auto nest_type = pick_nest_type(floor, nest_types);
    if (!nest_type) {
        return false;
    }

    const auto &nest = nest_types.at(*nest_type);
    nest.prepare_filter(*player_ptr->current_floor_ptr);
    get_mon_num_prep_enum(floor, nest.monrace_hook);
    MonsterEntity align;
    align.sub_align = SUB_ALIGN_NEUTRAL;

    auto nest_mon_info_list = pick_nest_monraces(*player_ptr->current_floor_ptr, align);
    if (!nest_mon_info_list) {
        return false;
    }

    const auto center = find_space(player_ptr, dd_ptr, 11, 25);
    if (!center) {
        return false;
    }

    place_pit_nest_rooms(player_ptr, *center);

    constexpr auto fmt_nest = _("モンスター部屋(nest)({}{})を生成します。", "Monster nest ({}{})");
    const auto &nest_filter = PitNestFilter::get_instance();
    msg_print_wizard(*player_ptr->current_floor_ptr, CHEAT_DUNGEON, fmt_nest, nest.name, nest_filter.nest_subtype(*nest_type));
    place_monsters_in_nest(player_ptr, *center, *nest_mon_info_list);
    output_debug_nest(*player_ptr->current_floor_ptr, *nest_mon_info_list);
    return true;
}
