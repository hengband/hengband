/*!
 * @file target-describer.cpp
 * @brief 注視しているマスの地形、アイテム、モンスターの説明を作る
 */

#include "target/target-describer.h"
#include "action/travel-execution.h"
#include "bot/bot-json-output.h"
#include "core/stuff-handler.h"
#include "core/window-redrawer.h"
#include "dungeon/quest.h"
#include "flavor/flavor-describer.h"
#include "floor/object-scanner.h"
#include "game-option/input-options.h"
#include "grid/grid.h"
#include "io/cursor.h"
#include "io/input-key-acceptor.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "object/item-tester-hooker.h"
#include "player-base/player-race.h"
#include "player/player-status-table.h"
#include "player/player-view.h"
#include "system/building-type-definition.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/dungeon/dungeon-list.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/enums/terrain/terrain-tag.h"
#include "system/floor/floor-info.h"
#include "system/floor/town-list.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/player/player-level.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "target/target-types.h"
#include "term/screen-processor.h"
#include "timed-effect/timed-effects.h"
#include "tracking/lore-tracker.h"
#include "view/display-lore.h"
#include "view/display-messages.h"
#include "window/display-sub-windows.h"
#include "world/world.h"
#include <fmt/format.h>
#include <vector>
#ifdef JP
#else
#include "locale/english.h"
#endif

namespace {
constexpr short CONTINUOUS_DESCRIPTION = 256;

class GridExamination {
public:
    GridExamination(FloorType &floor, POSITION y, POSITION x, target_type mode, concptr info);
    POSITION y;
    POSITION x;
    target_type mode;
    bool boring = true;
    concptr info;
    concptr s1 = "";
    concptr s2 = "";
    concptr s3 = "";
    concptr x_info = "";
    char query = '\001';
    std::vector<short> floor_item_index;
    Grid *g_ptr;
    MonsterEntity *m_ptr;
    OBJECT_IDX next_o_idx = 0;
    short terrain_id = 0;
    std::string name = "";

    bool matches_terrain(TerrainTag tag) const;
    void set_terrain_id(TerrainTag tag);
    Pos2D get_position() const
    {
        return { this->y, this->x };
    }
};

GridExamination::GridExamination(FloorType &floor, POSITION y, POSITION x, target_type mode, concptr info)
    : y(y)
    , x(x)
    , mode(mode)
    , info(info)
{
    this->g_ptr = &floor.grid_array[y][x];
    this->m_ptr = &floor.m_list[this->g_ptr->m_idx];
    this->next_o_idx = 0;
}

bool GridExamination::matches_terrain(TerrainTag tag) const
{
    return this->terrain_id == TerrainList::get_instance().get_terrain_id(tag);
}

void GridExamination::set_terrain_id(TerrainTag tag)
{
    this->terrain_id = TerrainList::get_instance().get_terrain_id(tag);
}
}

bool show_gold_on_floor = false;

/*!
 * @brief 注視コマンドに表示する「レベルアップまでに倒す必要のある数」を求める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param monster 対象のモンスター
 * @return 表示文字列 ("**" / "??" / 3桁の数)
 */
std::string evaluate_monster_exp(PlayerType *player_ptr, const MonsterEntity &monster)
{
    auto &pl = PlayerLevel::get_instance();
    const auto player_level = pl.current();
    const auto &monrace = monster.get_apparent_monrace();
    if ((player_level >= PLAYER_MAX_MAX_LEVEL) || PlayerRace(player_ptr).equals(PlayerRaceType::ANDROID)) {
        return "**";
    }

    if (!monster.get_apparent_record().has_been_killed() || monster.mflag2.has(MonsterConstantFlagType::KAGE)) {
        if (!AngbandWorld::get_instance().wizard) {
            return "??";
        }
    }

    int32_t exp_mon = monrace.mexp * monrace.level;
    uint32_t exp_mon_frac = 0;
    s64b_div(&exp_mon, &exp_mon_frac, 0, (pl.max_level() + 2));

    int exp_adv = calc_next_level_exp_x100(player_level, player_ptr->expfact, false);
    uint32_t exp_adv_frac = 0;
    s64b_div(&exp_adv, &exp_adv_frac, 0, 100);

    s64b_sub(&exp_adv, &exp_adv_frac, player_ptr->exp, player_ptr->exp_frac);

    s64b_add(&exp_adv, &exp_adv_frac, exp_mon, exp_mon_frac);
    s64b_sub(&exp_adv, &exp_adv_frac, 0, 1);

    s64b_div(&exp_adv, &exp_adv_frac, exp_mon, exp_mon_frac);

    const auto num = std::min<uint32_t>(999, exp_adv_frac);
    return fmt::format("{:03}", num);
}

static void describe_scan_result(const FloorType &floor, GridExamination *ge_ptr)
{
    if (!easy_floor) {
        return;
    }

    ge_ptr->floor_item_index = scan_floor_items(floor, ge_ptr->get_position(), { ScanFloorMode::ONLY_MARKED }, AllMatchItemTester());
    if (!ge_ptr->floor_item_index.empty()) {
        ge_ptr->x_info = _("x物 ", "x,");
    }
}

static void describe_target(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    if (!player_ptr->is_located_at({ ge_ptr->y, ge_ptr->x })) {
        ge_ptr->s1 = _("ターゲット:", "Target:");
        return;
    }

#ifdef JP
    ge_ptr->s1 = "あなたは";
    ge_ptr->s2 = "の上";
    ge_ptr->s3 = "にいる";
#else
    ge_ptr->s1 = "You are ";
    ge_ptr->s2 = "on ";
#endif
}

static ProcessResult describe_hallucinated_target(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    if (!player_ptr->effects()->hallucination().is_active()) {
        return ProcessResult::PROCESS_CONTINUE;
    }

    concptr name = _("何か奇妙な物", "something strange");
#ifdef JP
    const auto out_val = fmt::format("{}{}{}{} [{}]", ge_ptr->s1, name, ge_ptr->s2, ge_ptr->s3, ge_ptr->info);
#else
    const auto out_val = fmt::format("{}{}{}{} [{}]", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, name, ge_ptr->info);
#endif
    prt(out_val, 0, 0);
    move_cursor_relative(ge_ptr->y, ge_ptr->x);
    ge_ptr->query = inkey();
    if ((ge_ptr->query != '\r') && (ge_ptr->query != '\n')) {
        return ProcessResult::PROCESS_TRUE;
    }

    return ProcessResult::PROCESS_FALSE;
}

static bool describe_grid_lore(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    BotDrawnScreenScope bot_screen;
    screen_save();
    screen_roff(player_ptr, ge_ptr->m_ptr->ap_r_idx, MONSTER_LORE_NORMAL);
    term_addstr(-1, TERM_WHITE, fmt::format(_("  [r思 {}{}]", "  [r,{}{}]"), ge_ptr->x_info, ge_ptr->info));
    ge_ptr->query = inkey();
    screen_load();
    return ge_ptr->query != 'r';
}

static void describe_grid_monster(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    bool recall = false;
    const auto m_name = monster_desc(player_ptr, *ge_ptr->m_ptr, MD_INDEF_VISIBLE);
    while (true) {
        if (recall) {
            if (describe_grid_lore(player_ptr, ge_ptr)) {
                return;
            }

            recall = false;
            continue;
        }

        std::string acount = evaluate_monster_exp(player_ptr, *ge_ptr->m_ptr);
        const auto mon_desc = ge_ptr->m_ptr->build_looking_description(true);
#ifdef JP
        const auto out_val = fmt::format("[{}]{}{}({}){}{} [r思 {}{}]", acount, ge_ptr->s1, m_name, mon_desc, ge_ptr->s2, ge_ptr->s3, ge_ptr->x_info, ge_ptr->info);
#else
        const auto out_val = fmt::format("[{}]{}{}{}{}({}) [r, {}{}]", acount, ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, m_name, mon_desc, ge_ptr->x_info, ge_ptr->info);
#endif
        prt(out_val, 0, 0);
        move_cursor_relative(ge_ptr->y, ge_ptr->x);
        ge_ptr->query = inkey();
        if (ge_ptr->query != 'r') {
            return;
        }

        recall = true;
    }
}

static void describe_monster_person(GridExamination *ge_ptr)
{
    const auto &monrace = ge_ptr->m_ptr->get_apparent_monrace();
    ge_ptr->s1 = _("それは", "It is ");
    if (monrace.is_female()) {
        ge_ptr->s1 = _("彼女は", "She is ");
    } else if (monrace.is_male()) {
        ge_ptr->s1 = _("彼は", "He is ");
    }

#ifdef JP
    ge_ptr->s2 = "を";
    ge_ptr->s3 = "持っている";
#else
    ge_ptr->s2 = "carrying ";
#endif
}

static short describe_monster_item(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    for (const auto this_o_idx : ge_ptr->m_ptr->hold_o_idx_list) {
        const auto &item = *player_ptr->current_floor_ptr->o_list[this_o_idx];
        const auto item_name = describe_flavor(player_ptr, item, 0);
#ifdef JP
        const auto out_val = fmt::format("{}{}{}{}[{}]", ge_ptr->s1, item_name, ge_ptr->s2, ge_ptr->s3, ge_ptr->info);
#else
        const auto out_val = fmt::format("{}{}{}{} [{}]", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, item_name, ge_ptr->info);
#endif
        prt(out_val, 0, 0);
        move_cursor_relative(ge_ptr->y, ge_ptr->x);
        ge_ptr->query = inkey();
        if ((ge_ptr->query != '\r') && (ge_ptr->query != '\n') && (ge_ptr->query != ' ') && (ge_ptr->query != 'x')) {
            return ge_ptr->query;
        }

        if ((ge_ptr->query == ' ') && !(ge_ptr->mode & TARGET_LOOK)) {
            return ge_ptr->query;
        }

        ge_ptr->s2 = _("をまた", "also carrying ");
    }

    return CONTINUOUS_DESCRIPTION;
}

static bool within_char_util(const short input)
{
    return (input > -127) && (input < 128);
}

static short describe_grid(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    if (!ge_ptr->g_ptr->has_monster() || !player_ptr->current_floor_ptr->m_list[ge_ptr->g_ptr->m_idx].ml) {
        return CONTINUOUS_DESCRIPTION;
    }

    ge_ptr->boring = false;
    LoreTracker::get_instance().set_trackee(ge_ptr->m_ptr->ap_r_idx);
    health_track(*player_ptr->current_floor_ptr, ge_ptr->g_ptr->m_idx);
    redraw_stuff(player_ptr);
    window_stuff(player_ptr);
    describe_grid_monster(player_ptr, ge_ptr);
    if ((ge_ptr->query != '\r') && (ge_ptr->query != '\n') && (ge_ptr->query != ' ') && (ge_ptr->query != 'x')) {
        return ge_ptr->query;
    }

    if ((ge_ptr->query == ' ') && !(ge_ptr->mode & TARGET_LOOK)) {
        return ge_ptr->query;
    }

    describe_monster_person(ge_ptr);
    const auto monster_item_description = describe_monster_item(player_ptr, ge_ptr);
    if (within_char_util(monster_item_description)) {
        return (char)monster_item_description;
    }

#ifdef JP
    ge_ptr->s2 = "の上";
    ge_ptr->s3 = "にいる";
#else
    ge_ptr->s2 = "on ";
#endif
    return CONTINUOUS_DESCRIPTION;
}

static short describe_footing(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    if (ge_ptr->floor_item_index.size() != 1) {
        return CONTINUOUS_DESCRIPTION;
    }

    const auto &item = *player_ptr->current_floor_ptr->o_list[ge_ptr->floor_item_index[0]];
    const auto item_name = describe_flavor(player_ptr, item, 0);
#ifdef JP
    const auto out_val = fmt::format("{}{}{}{}[{}]", ge_ptr->s1, item_name, ge_ptr->s2, ge_ptr->s3, ge_ptr->info);
#else
    const auto out_val = fmt::format("{}{}{}{} [{}]", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, item_name, ge_ptr->info);
#endif
    prt(out_val, 0, 0);
    move_cursor_relative(ge_ptr->y, ge_ptr->x);
    ge_ptr->query = inkey();
    return ge_ptr->query;
}

static short describe_footing_items(GridExamination *ge_ptr)
{
    if (!ge_ptr->boring) {
        return CONTINUOUS_DESCRIPTION;
    }

#ifdef JP
    const auto out_val = fmt::format("{} {}個のアイテム{}{} ['x'で一覧, {}]", ge_ptr->s1, ge_ptr->floor_item_index.size(), ge_ptr->s2, ge_ptr->s3, ge_ptr->info);
#else
    const auto out_val = fmt::format("{}{}{}a pile of {} items [x,{}]", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, ge_ptr->floor_item_index.size(), ge_ptr->info);
#endif
    prt(out_val, 0, 0);
    move_cursor_relative(ge_ptr->y, ge_ptr->x);
    ge_ptr->query = inkey();
    if (ge_ptr->query != 'x' && ge_ptr->query != ' ') {
        return ge_ptr->query;
    }

    return CONTINUOUS_DESCRIPTION;
}

static char describe_footing_many_items(PlayerType *player_ptr, GridExamination *ge_ptr, int *min_width)
{
    while (true) {
        screen_save();
        show_gold_on_floor = true;
        (void)show_floor_items(player_ptr, 0, ge_ptr->y, ge_ptr->x, min_width, AllMatchItemTester());
        show_gold_on_floor = false;
#ifdef JP
        const auto out_val = fmt::format("{} {}個のアイテム{}{} [Enterで次へ, {}]", ge_ptr->s1, ge_ptr->floor_item_index.size(), ge_ptr->s2, ge_ptr->s3, ge_ptr->info);
#else
        const auto out_val = fmt::format("{}{}{}a pile of {} items [Enter,{}]", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, ge_ptr->floor_item_index.size(), ge_ptr->info);
#endif
        prt(out_val, 0, 0);
        ge_ptr->query = inkey();
        screen_load();
        if (ge_ptr->query != '\n' && ge_ptr->query != '\r') {
            return ge_ptr->query;
        }

        if (ge_ptr->g_ptr->o_idx_list.size() < 2) {
            continue;
        }

        ge_ptr->g_ptr->o_idx_list.rotate(*player_ptr->current_floor_ptr);

        // ターゲットしている床の座標を渡す必要があるので、window_stuff経由ではなく直接呼び出す
        fix_floor_item_list(player_ptr, { ge_ptr->y, ge_ptr->x });
    }
}

static short loop_describing_grid(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    if (ge_ptr->floor_item_index.empty()) {
        return CONTINUOUS_DESCRIPTION;
    }

    auto min_width = 0;
    while (true) {
        const auto footing_description = describe_footing(player_ptr, ge_ptr);
        if (within_char_util(footing_description)) {
            return (char)footing_description;
        }

        const auto footing_descriptions = describe_footing_items(ge_ptr);
        if (within_char_util(footing_descriptions)) {
            return (char)footing_descriptions;
        }

        return describe_footing_many_items(player_ptr, ge_ptr, &min_width);
    }
}

static short describe_footing_sight(PlayerType *player_ptr, GridExamination *ge_ptr, const ItemEntity &item)
{
    if (item.marked.has_not(OmType::FOUND)) {
        return CONTINUOUS_DESCRIPTION;
    }

    ge_ptr->boring = false;
    const auto item_name = describe_flavor(player_ptr, item, 0);
#ifdef JP
    const auto out_val = fmt::format("{}{}{}{}[{}]", ge_ptr->s1, item_name, ge_ptr->s2, ge_ptr->s3, ge_ptr->info);
#else
    const auto out_val = fmt::format("{}{}{}{} [{}]", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, item_name, ge_ptr->info);
#endif
    prt(out_val, 0, 0);
    move_cursor_relative(ge_ptr->y, ge_ptr->x);
    ge_ptr->query = inkey();
    if ((ge_ptr->query != '\r') && (ge_ptr->query != '\n') && (ge_ptr->query != ' ') && (ge_ptr->query != 'x')) {
        return ge_ptr->query;
    }

    if ((ge_ptr->query == ' ') && !(ge_ptr->mode & TARGET_LOOK)) {
        return ge_ptr->query;
    }

    ge_ptr->s1 = item.number == 1 ? _("それは", "It is ") : _("それらは", "They are ");
#ifdef JP
    ge_ptr->s2 = "の上";
    ge_ptr->s3 = "に見える";
#else
    ge_ptr->s2 = "on ";
#endif
    return CONTINUOUS_DESCRIPTION;
}

static int16_t sweep_footing_items(PlayerType *player_ptr, GridExamination *ge_ptr)
{
    for (const auto this_o_idx : ge_ptr->g_ptr->o_idx_list) {
        const auto &item = *player_ptr->current_floor_ptr->o_list[this_o_idx];
        const auto ret = describe_footing_sight(player_ptr, ge_ptr, item);
        if (within_char_util(ret)) {
            return (char)ret;
        }
    }

    return CONTINUOUS_DESCRIPTION;
}

/*!
 * @brief 注視している地形の名前を決める
 * @param floor フロアへの参照
 * @param ge_ptr マスの調査状態
 * @return 地形の名前
 * @details 定義は terrain_id からその場で取る。調査状態に定義のポインタは持たない。
 */
static std::string decide_target_floor(FloorType &floor, GridExamination *ge_ptr)
{
    const auto &terrain = TerrainList::get_instance().get_terrain(ge_ptr->terrain_id);
    if (terrain.flags.has(TerrainCharacteristics::QUEST_ENTER)) {
        const auto &quests = QuestList::get_instance();
        const auto quest_id = i2enum<QuestId>(ge_ptr->g_ptr->special);
        const auto &quest = quests.get_quest(quest_id);
        constexpr auto fmt = _("クエスト「{}」({}階相当)", "the entrance to the quest '{}'(level {})");

        return fmt::format(fmt, quest.name, quest.level);
    }

    if (terrain.flags.has(TerrainCharacteristics::BLDG) && !floor.inside_arena) {
        return buildings[enum2i(terrain.building_type)].name;
    }

    if (terrain.flags.has(TerrainCharacteristics::ENTRANCE)) {
        const auto dungeon_id = i2enum<DungeonId>(ge_ptr->g_ptr->special);
        const auto &dungeon = DungeonList::get_instance().get_dungeon(dungeon_id);
        return dungeon.describe_depth();
    }

    if (terrain.flags.has(TerrainCharacteristics::TOWN)) {
        return TownList::get_instance().get_town(ge_ptr->g_ptr->special).get_name();
    }

    if (AngbandWorld::get_instance().is_wild_mode() && (ge_ptr->matches_terrain(TerrainTag::FLOOR))) {
        return _("道", "road");
    }

    return terrain.name;
}

static std::string describe_grid_monster_all(GridExamination *ge_ptr)
{
    if (!AngbandWorld::get_instance().wizard) {
#ifdef JP
        return fmt::format("{}{}{}{}[{}]", ge_ptr->s1, ge_ptr->name, ge_ptr->s2, ge_ptr->s3, ge_ptr->info);
#else
        return fmt::format("{}{}{}{} [{}]", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, ge_ptr->name, ge_ptr->info);
#endif
    }

    std::string f_idx_str;
    if (ge_ptr->g_ptr->mimic) {
        f_idx_str = fmt::format("{}/{}", ge_ptr->g_ptr->feat, ge_ptr->g_ptr->mimic);
    } else {
        f_idx_str = std::to_string(ge_ptr->g_ptr->feat);
    }

#ifdef JP
    return fmt::format("{}{}{}{}[{}] {:x} {} {} {} {} ({},{}) {}", ge_ptr->s1, ge_ptr->name, ge_ptr->s2, ge_ptr->s3, ge_ptr->info, ge_ptr->g_ptr->info, f_idx_str, ge_ptr->g_ptr->get_distance(GridFlow::NORMAL), ge_ptr->g_ptr->get_cost(GridFlow::NORMAL), ge_ptr->g_ptr->when, ge_ptr->y, ge_ptr->x, Travel::get_instance().get_cost({ ge_ptr->y, ge_ptr->x }));
#else
    return fmt::format("{}{}{}{} [{}] {:x} {} {} {} {} ({},{})", ge_ptr->s1, ge_ptr->s2, ge_ptr->s3, ge_ptr->name, ge_ptr->info, ge_ptr->g_ptr->info, f_idx_str, ge_ptr->g_ptr->get_distance(GridFlow::NORMAL), ge_ptr->g_ptr->get_cost(GridFlow::NORMAL), ge_ptr->g_ptr->when, ge_ptr->y, ge_ptr->x);
#endif
}

/*!
 * @brief xまたはlで指定したグリッドにあるアイテムやモンスターの説明を記述する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 指定グリッドのY座標
 * @param x 指定グリッドのX座標
 * @param mode x (KILL)かl (LOOK)
 * @param info 記述用文字列
 * @return 入力キー
 * @todo xとlで処理を分ける？
 */
char examine_grid(PlayerType *player_ptr, const POSITION y, const POSITION x, target_type mode, concptr info)
{
    auto &floor = *player_ptr->current_floor_ptr;
    GridExamination tmp_eg(floor, y, x, mode, info);
    GridExamination *ge_ptr = &tmp_eg;
    describe_scan_result(floor, ge_ptr);
    describe_target(player_ptr, ge_ptr);
    ProcessResult next_target = describe_hallucinated_target(player_ptr, ge_ptr);
    switch (next_target) {
    case ProcessResult::PROCESS_FALSE:
        return '\0';
    case ProcessResult::PROCESS_TRUE:
        return ge_ptr->query;
    default:
        break;
    }

    const auto description_grid = describe_grid(player_ptr, ge_ptr);
    if (within_char_util(description_grid)) {
        return (char)description_grid;
    }

    const auto loop_description = loop_describing_grid(player_ptr, ge_ptr);
    if (within_char_util(loop_description)) {
        return (char)loop_description;
    }

    const auto footing_items_description = sweep_footing_items(player_ptr, ge_ptr);
    if (within_char_util(footing_items_description)) {
        return (char)footing_items_description;
    }

    ge_ptr->terrain_id = ge_ptr->g_ptr->get_terrain_id(TerrainKind::MIMIC);
    if (!ge_ptr->g_ptr->is_mark() && !player_can_see_bold(player_ptr, { y, x })) {
        ge_ptr->set_terrain_id(TerrainTag::NONE);
    }

    const auto &terrain = TerrainList::get_instance().get_terrain(ge_ptr->terrain_id);
    if (!ge_ptr->boring && terrain.flags.has_not(TerrainCharacteristics::REMEMBER)) {
        return (ge_ptr->query != '\r') && (ge_ptr->query != '\n') ? ge_ptr->query : 0;
    }

    /*
     * グローバル変数への代入をここで行っているので動かしたくない
     * 安全を確保できたら構造体から外すことも検討する
     */
    ge_ptr->name = decide_target_floor(floor, ge_ptr);
    auto is_in = terrain.flags.has_none_of({ TerrainCharacteristics::MOVE, TerrainCharacteristics::CAN_FLY });
    is_in |= terrain.flags.has_none_of({ TerrainCharacteristics::LOS, TerrainCharacteristics::TREE });
    is_in |= terrain.flags.has(TerrainCharacteristics::TOWN);
    if (*ge_ptr->s2 && is_in) {
        ge_ptr->s2 = _("の中", "in ");
    }

    auto is_entrance = terrain.flags.has(TerrainCharacteristics::STORE);
    is_entrance |= terrain.flags.has(TerrainCharacteristics::QUEST_ENTER);
    is_entrance |= terrain.flags.has(TerrainCharacteristics::BLDG) && !floor.inside_arena;
    is_entrance |= terrain.flags.has(TerrainCharacteristics::ENTRANCE);
    if (is_entrance) {
        ge_ptr->s2 = _("の入口", "");
    }
#ifdef JP
#else
    else {
        auto is_normal_terrain = terrain.flags.has(TerrainCharacteristics::FLOOR);
        is_normal_terrain |= terrain.flags.has(TerrainCharacteristics::TOWN);
        is_normal_terrain |= terrain.flags.has(TerrainCharacteristics::SHALLOW);
        is_normal_terrain |= terrain.flags.has(TerrainCharacteristics::DEEP);
        if (is_normal_terrain) {
            ge_ptr->s3 = "";
        } else {
            ge_ptr->s3 = (is_a_vowel(ge_ptr->name[0])) ? "an " : "a ";
        }
    }
#endif

    prt(describe_grid_monster_all(ge_ptr), 0, 0);
    move_cursor_relative(y, x);
    ge_ptr->query = inkey();
    if ((ge_ptr->query != '\r') && (ge_ptr->query != '\n')) {
        return ge_ptr->query;
    }

    return 0;
}
