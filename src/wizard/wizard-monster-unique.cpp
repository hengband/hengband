/*!
 * @file wizard-monster-unique.cpp
 * @brief デバッグコマンドからフロア相当のユニークを出す
 */

#include "wizard/wizard-monster-unique.h"
#include "dungeon/dungeon-flag-types.h"
#include "floor/floor-base-definitions.h"
#include "game-option/birth-options.h"
#include "game-option/cheat-types.h"
#include "io/input-key-requester.h"
#include "locale/language-switcher.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "monster-floor/monster-generator.h"
#include "monster-floor/place-monster-types.h"
#include "monster/monster-list.h"
#include "monster/monster-util.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/dungeon/dungeon-list.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/floor/floor-info.h"
#include "system/floor/wilderness-grid.h"
#include "system/monrace/monrace-allocation.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-service.h"
#include "system/player-type-definition.h"
#include "util/bit-flags-calculator.h"
#include "util/finalizer.h"
#include "view/display-messages.h"
#include "wizard/wizard-messages.h"
#include <algorithm>
#include <tl/expected.hpp>
#include <vector>

namespace {

constexpr int generate_scatter_distance = 5;
constexpr int summon_scatter_distance = 2;

int repeat_count()
{
    const auto requested = command_arg == 0 ? 1 : static_cast<int>(command_arg);
    return std::clamp(requested, 1, 999);
}

int scatter_distance(const UniqueMonsterPlacement placement)
{
    return placement == UniqueMonsterPlacement::SUMMON ? summon_scatter_distance : generate_scatter_distance;
}

/*!
 * @brief 合体ユニークの分離先に、生存している種族があるかを返す
 * @param unified_id 合体元の種族
 * @return 分離先のどれかが生存しているとき true
 */
bool has_living_separation(const MonraceId unified_id)
{
    const auto &groups = MonraceList::get_unified_uniques();
    const auto found = groups.find(unified_id);
    if (found == groups.end()) {
        return false;
    }

    return std::ranges::any_of(found->second, [](const MonraceId separate_id) {
        return !MonraceService::is_dead_unique(separate_id);
    });
}

/*!
 * @brief 抽選に残す生存状態を返す
 * @param monrace_id 判定する種族
 */
UniqueCandidateStatus candidate_status(const MonraceId monrace_id)
{
    const auto &population_state = MonracePopulations::get_instance().get_population(monrace_id);
    const auto population = UniqueMonsterCandidate::population(population_state.get_max_number(), population_state.get_current_number());
    const auto separated_alive = (population == UniqueCandidateStatus::DEAD) && has_living_separation(monrace_id);
    return UniqueMonsterCandidate::restore_separated_survivor(population, separated_alive);
}

BIT_FLAGS place_mode(const UniqueMonsterPlacement placement)
{
    if (placement == UniqueMonsterPlacement::SUMMON) {
        return PM_ALLOW_GROUP | PM_ALLOW_UNIQUE;
    }

    return PM_ALLOW_SLEEP | PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_QUEST;
}

/*!
 * @brief ユニーク選定の基準階を返す
 * @param placement 生成か召喚か
 * @details 地下は dun_level を渡す。地上は入口の最浅階か、入口が無ければ広域マスの階層を渡す。選択と召喚の +5 は level_cap が行う。
 */
int current_level_cap(const PlayerType *player_ptr, const UniqueMonsterPlacement placement)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    int wilderness_level = 0;
    tl::optional<int> entrance_min_depth;
    if (!floor.is_underground()) {
        const auto &grid = WildernessGrids::get_instance().get_player_grid();
        wilderness_level = grid.get_level();
        if (grid.get_entrance() != DungeonId::WILDERNESS) {
            entrance_min_depth = DungeonList::get_instance().get_dungeon(grid.get_entrance()).mindepth;
        }
    }

    return MonsterDebugLevelCap::level_cap(floor.is_underground(), floor.dun_level, wilderness_level, entrance_min_depth, placement);
}

/*!
 * @brief 今いる場所に出るユニークを 1 体選ぶ
 * @param cap 生成階層の上限。nasty はこの値のあとでかかる
 * @return 種族。候補が無いときは理由を返す
 * @details 出現の可否は通常のランダム生成と同じく、場所の生成条件と現在階の is_permitted に従う。失敗理由は nasty の最大加算までを範囲にする。
 */
tl::expected<MonraceId, UniqueRollFailure> roll_floor_unique(PlayerType *player_ptr, const int cap)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto &dungeon = floor.get_dungeon_definition();
    const auto maze = dungeon.flags.has(DungeonFeatureType::MAZE);
    constexpr auto mode = PM_ALLOW_UNIQUE;
    const auto allows_nasty = any_bits(mode, PM_ARENA) || dungeon.flags.has_not(DungeonFeatureType::BEGINNER);
    const auto ceiling = MonsterDebugLevelCap::lottery_ceiling(cap, maze, ironman_nightmare, allows_nasty);
    get_mon_num_prep_enum(floor, floor.get_monrace_hook());
    const auto &monraces = MonraceList::get_instance();
    auto &table = MonraceAllocationTable::get_instance();
    std::vector<UniqueCandidateStatus> statuses;
    for (auto &entry : table) {
        const auto &monrace = monraces.get_monrace(entry.index);
        if ((entry.prob1 <= 0) || monrace.kind_flags.has_not(MonsterKindType::UNIQUE)) {
            entry.prob2 = 0;
            continue;
        }

        if ((entry.prob2 <= 0) || (entry.level > ceiling)) {
            statuses.push_back(UniqueCandidateStatus::OUT_OF_RANGE);
            entry.prob2 = 0;
            continue;
        }

        const auto candidate = candidate_status(entry.index);
        statuses.push_back(candidate);
        if (candidate != UniqueCandidateStatus::PLACEABLE) {
            entry.prob2 = 0;
        }
    }

    if (const auto why = UniqueMonsterCandidate::failure(statuses); why != UniqueRollFailure::NOT_SELECTED) {
        return tl::make_unexpected(why);
    }

    const auto race = get_mon_num(*player_ptr->current_floor_ptr, 0, cap, mode);
    if (!MonraceList::is_valid(race)) {
        return tl::make_unexpected(UniqueRollFailure::NOT_SELECTED);
    }

    return race;
}

/*!
 * @brief 選んだユニークを置く
 * @param placement 生成か召喚か
 * @return 置けたら true
 * @details 配置は通常の生成と同じ判定のまま行う。
 */
bool place_rolled_unique(PlayerType *player_ptr, const MonraceId race, const UniqueMonsterPlacement placement)
{
    const auto pos = mon_scatter(player_ptr, race, player_ptr->get_position(), scatter_distance(placement));
    if (!pos) {
        return false;
    }

    return place_specific_monster(player_ptr, pos->y, pos->x, race, place_mode(placement)).has_value();
}

}

/*!
 * @brief ユニーク生成の階層上限を返す
 * @param underground 地下なら true。このとき dungeon_level を標準階層にする
 * @param dungeon_level 地下の現在階
 * @param wilderness_level 入口の無い地上の標準階層
 * @param entrance_min_depth 入口がある地上なら、そのダンジョンの最浅階
 * @param placement 召喚なら標準階層に 5 を足す
 * @return get_mon_num に渡す上限。nasty はこの値のあとでかかる
 * @details 標準階層の選択と召喚の +5 は、この関数だけが行う。
 */
int MonsterDebugLevelCap::level_cap(const bool underground, const int dungeon_level, const int wilderness_level, const tl::optional<int> entrance_min_depth, const UniqueMonsterPlacement placement)
{
    auto standard = wilderness_level;
    if (underground) {
        standard = dungeon_level;
    } else if (entrance_min_depth) {
        standard = *entrance_min_depth;
    }

    if (placement == UniqueMonsterPlacement::SUMMON) {
        return standard + 5;
    }

    return standard;
}

/*!
 * @brief 抽選が到達し得る階層の上限を返す
 * @param cap 標準階層。召喚の +5 を含む
 * @param maze 迷宮ダンジョンなら true。MAZE_MONSTER_LEVEL_BONUS と MAZE_NASTY_LEVEL_BONUS を足す
 * @param nightmare 悪夢モードなら true。置換式の最大と、通常の nasty 上限の大きい方を使う
 * @param allows_nasty PM_ARENA か、BEGINNER でないダンジョンのとき true。偽なら nasty を足さない
 * @return この値より深いユニークは失敗理由に含めず、重みも残さない
 * @details 加算の有無は get_mon_num と同じである。迷宮の階層加算は nasty の前に入る。
 */
int MonsterDebugLevelCap::lottery_ceiling(const int cap, const bool maze, const bool nightmare, const bool allows_nasty)
{
    auto boosted = cap;
    if (maze) {
        boosted += MAZE_MONSTER_LEVEL_BONUS;
    }

    if (!allows_nasty) {
        return boosted;
    }

    auto nasty = MAX_DEPTH_NASTY_MONSTER;
    if (maze) {
        nasty += MAZE_NASTY_LEVEL_BONUS;
    }

    const auto normal_ceiling = boosted + nasty;
    if (!nightmare) {
        return normal_ceiling;
    }

    const auto nightmare_ceiling = 1 + boosted * MAX_DEPTH;
    return std::max(nightmare_ceiling, normal_ceiling);
}

/*!
 * @brief 生存数から、ユニークを今置けるかを返す
 * @param max_num 最大数。0 は撃破済み
 * @param cur_num 今いる数
 * @return 置ける、撃破済み、既にいる、のいずれか
 */
UniqueCandidateStatus UniqueMonsterCandidate::population(const int max_num, const int cur_num)
{
    if (max_num == 0) {
        return UniqueCandidateStatus::DEAD;
    }

    if (cur_num >= max_num) {
        return UniqueCandidateStatus::ALREADY_PRESENT;
    }

    return UniqueCandidateStatus::PLACEABLE;
}

/*!
 * @brief 死亡した合体ユニークを、分離先が生きていれば抽選対象に戻す
 * @param population 合体元の生存状態
 * @param living_separation 分離先のどれかが生存しているとき true
 * @return 分離先が生きている死亡合体は PLACEABLE。それ以外は population のまま
 * @details get_mon_num は死亡した合体元の重みから分離先を選ぶ。
 */
UniqueCandidateStatus UniqueMonsterCandidate::restore_separated_survivor(const UniqueCandidateStatus population, const bool living_separation)
{
    if ((population == UniqueCandidateStatus::DEAD) && living_separation) {
        return UniqueCandidateStatus::PLACEABLE;
    }

    return population;
}

/*!
 * @brief 候補一覧から、1 体も置けない理由を返す
 * @param statuses ユニークの状態
 * @return 候補がいるときは抽選前を表す NOT_SELECTED。いないときは全滅、既にいる、範囲外のいずれか
 * @details 撃破済みは、範囲内のユニークが全て死んでいるときだけである。
 */
UniqueRollFailure UniqueMonsterCandidate::failure(const std::span<const UniqueCandidateStatus> statuses)
{
    bool any_placeable = false;
    bool any_dead = false;
    bool any_present = false;
    for (const auto candidate : statuses) {
        switch (candidate) {
        case UniqueCandidateStatus::PLACEABLE:
            any_placeable = true;
            break;
        case UniqueCandidateStatus::DEAD:
            any_dead = true;
            break;
        case UniqueCandidateStatus::ALREADY_PRESENT:
            any_present = true;
            break;
        case UniqueCandidateStatus::OUT_OF_RANGE:
            break;
        }
    }

    if (any_placeable) {
        return UniqueRollFailure::NOT_SELECTED;
    }

    if (any_present) {
        return UniqueRollFailure::ALREADY_PRESENT;
    }

    if (any_dead) {
        return UniqueRollFailure::ALL_DEFEATED;
    }

    return UniqueRollFailure::NONE_IN_RANGE;
}

/*!
 * @brief ユニークを出せなかった理由の文を返す
 * @param failure 出せなかった理由
 * @return プレイヤーへ出す文
 */
std::string UniqueMonsterCandidate::message(const UniqueRollFailure failure)
{
    switch (failure) {
    case UniqueRollFailure::ALL_DEFEATED:
        return _("フロア相当のユニークモンスターは全て撃破済みだ。", "All unique monsters for this floor have been defeated.");
    case UniqueRollFailure::ALREADY_PRESENT:
        return _("フロア相当のユニークモンスターは既にいる。", "The unique monsters for this floor are already present.");
    case UniqueRollFailure::NONE_IN_RANGE:
        return _("この階層に生成できるユニークモンスターはいない。", "No unique monster can be generated for this floor.");
    case UniqueRollFailure::NOT_SELECTED:
        return _("フロア相当のユニークモンスターを生成できなかった。", "Could not generate a unique monster for this floor.");
    }
    return {};
}

/*!
 * @brief フロア相当のユニークを生成または召喚する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param placement 生成か召喚か
 */
void place_floor_unique_monsters(PlayerType *player_ptr, const UniqueMonsterPlacement placement)
{
    const auto restore_allocation = util::make_finalizer([player_ptr] {
        get_mon_num_prep_enum(*player_ptr->current_floor_ptr, player_ptr->current_floor_ptr->get_monrace_hook());
    });
    const auto cap = current_level_cap(player_ptr, placement);
    const auto count = repeat_count();
    int placed = 0;
    bool place_failed = false;
    auto last_failure = UniqueRollFailure::NONE_IN_RANGE;
    for (int i = 0; i < count; i++) {
        const auto rolled = roll_floor_unique(player_ptr, cap);
        if (!rolled) {
            last_failure = rolled.error();
            if (last_failure == UniqueRollFailure::NOT_SELECTED) {
                continue;
            }

            break;
        }

        if (!place_rolled_unique(player_ptr, *rolled, placement)) {
            place_failed = true;
            continue;
        }

        if (placement == UniqueMonsterPlacement::SUMMON) {
            sound(SoundKind::SUMMON);
        }

        placed++;
    }

    if (placed > 0) {
        return;
    }

    if (place_failed) {
        msg_print_wizard(*player_ptr->current_floor_ptr, CHEAT_MONSTER, "Monster isn't generated correctly...");
        return;
    }

    msg_print(UniqueMonsterCandidate::message(last_failure));
}
