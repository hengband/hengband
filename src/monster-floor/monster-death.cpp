#include "monster-floor/monster-death.h"
#include "artifact/fixed-art-generator.h"
#include "artifact/fixed-art-types.h"
#include "dungeon/quest-completion-checker.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "floor/floor-object.h"
#include "game-option/play-record-options.h"
#include "io/write-diary.h"
#include "main/music-definitions-table.h"
#include "main/sound-of-music.h"
#include "market/arena-entry.h"
#include "monster-attack/monster-attack-table.h"
#include "monster-floor/monster-death-util.h"
#include "monster-floor/monster-object.h"
#include "monster-floor/special-death-switcher.h"
#include "monster-race/race-brightness-mask.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "object-enchant/item-apply-magic.h"
#include "object-enchant/item-magic-applier.h"
#include "pet/pet-fall-off.h"
#include "player/patron.h"
#include "sv-definition/sv-other-types.h"
#include "sv-definition/sv-scroll-types.h"
#include "system/artifact/artifact-record.h"
#include "system/deferred-update-requests.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/inner-game-data.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/services/baseitem-monrace-service.h"
#include "timed-effect/timed-effects.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <fmt/format.h>

static void write_pet_death(PlayerType *player_ptr, MonsterDeath *md_ptr)
{
    md_ptr->md_y = md_ptr->m_ptr->fy;
    md_ptr->md_x = md_ptr->m_ptr->fx;
    if (record_named_pet && md_ptr->m_ptr->is_named_pet()) {
        const auto m_name = monster_desc(player_ptr, *md_ptr->m_ptr, MD_INDEF_VISIBLE);
        exe_write_diary(*player_ptr->current_floor_ptr, DiaryKind::NAMED_PET, 3, m_name);
    }
}

static void on_dead_explosion(PlayerType *player_ptr, MonsterDeath *md_ptr)
{
    for (const auto &blow : md_ptr->monrace->blows) {
        if (blow.method != RaceBlowMethodType::EXPLODE) {
            continue;
        }

        BIT_FLAGS flg = PROJECT_GRID | PROJECT_ITEM | PROJECT_KILL;
        AttributeType typ = mbe_info[enum2i(blow.effect)].explode_type;
        const auto damage = blow.damage_dice.roll();
        (void)project(player_ptr, md_ptr->m_idx, 3, md_ptr->md_y, md_ptr->md_x, damage, typ, flg);
        break;
    }
}

static void on_defeat_arena_monster(PlayerType *player_ptr, MonsterDeath *md_ptr)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    if (!floor.inside_arena || md_ptr->m_ptr->is_pet()) {
        return;
    }

    AngbandWorld::get_instance().set_arena(true);
    auto &entries = ArenaEntryList::get_instance();
    const auto is_true_victor = entries.is_player_true_victor();
    if (is_true_victor) {
        msg_print(_("素晴らしい！君こそ真の勝利者だ。", "You are a Genuine Champion!"));
    } else {
        msg_print(_("勝利！チャンピオンへの道を進んでいる。", "Victorious! You're on your way to becoming Champion."));
    }

    const auto &bi_key = entries.get_bi_key();
    if (bi_key.is_valid()) {
        ItemEntity item(bi_key);
        ItemMagicApplier(player_ptr, &item, floor.object_level, AM_NO_FIXED_ART).execute();
        (void)drop_near(player_ptr, item, md_ptr->get_position());
    }

    if (is_true_victor) {
        entries.increment_entry();
    }

    entries.increment_entry();
    if (!record_arena) {
        return;
    }

    const auto m_name = monster_desc(player_ptr, *md_ptr->m_ptr, MD_WRONGDOER_NAME);
    exe_write_diary(floor, DiaryKind::ARENA, 0, m_name);
}

static void drop_corpse(PlayerType *player_ptr, MonsterDeath *md_ptr)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    auto is_drop_corpse = one_in_(md_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE) ? 1 : 4);
    is_drop_corpse &= md_ptr->monrace->drop_flags.has_any_of({ MonsterDropType::DROP_CORPSE, MonsterDropType::DROP_SKELETON });
    is_drop_corpse &= !(floor.inside_arena || AngbandSystem::get_instance().is_phase_out() || md_ptr->cloned || ((md_ptr->m_ptr->r_idx == AngbandWorld::get_instance().today_mon) && md_ptr->m_ptr->is_pet()));
    if (!is_drop_corpse) {
        return;
    }

    bool corpse = false;
    if (md_ptr->monrace->drop_flags.has_not(MonsterDropType::DROP_SKELETON)) {
        corpse = true;
    } else if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_CORPSE) && md_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE)) {
        corpse = true;
    } else if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_CORPSE)) {
        if ((0 - ((md_ptr->m_ptr->maxhp) / 4)) > md_ptr->m_ptr->hp) {
            if (one_in_(5)) {
                corpse = true;
            }
        } else {
            if (!one_in_(5)) {
                corpse = true;
            }
        }
    }

    ItemEntity item({ ItemKindType::MONSTER_REMAINS, (corpse ? SV_CORPSE : SV_SKELETON) });
    ItemMagicApplier(player_ptr, &item, floor.object_level, AM_NO_FIXED_ART).execute();
    item.pval = enum2i(md_ptr->m_ptr->r_idx);
    (void)drop_near(player_ptr, item, md_ptr->get_position());
}

/*!
 * @brief アーティファクトのドロップ判定処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param md_ptr モンスター死亡構造体への参照ポインタ
 * @return 何かドロップするならドロップしたアーティファクトのID、何もドロップしないなら0
 */
static void drop_artifact_from_unique(PlayerType *player_ptr, MonsterDeath *md_ptr)
{
    const auto is_wizard = AngbandWorld::get_instance().wizard;
    for (const auto &[fa_id, chance] : md_ptr->monrace->get_drop_artifacts()) {
        if (!is_wizard && !evaluate_percent(chance)) {
            continue;
        }

        if (drop_single_artifact(player_ptr, md_ptr, fa_id)) {
            return;
        }
    }
}

/*!
 * @brief 特定アーティファクトのドロップ処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param md_ptr モンスター死亡構造体への参照ポインタ
 * @param fa_id ドロップを試みるアーティファクトID
 * @return ドロップするならtrue
 */
bool drop_single_artifact(PlayerType *player_ptr, MonsterDeath *md_ptr, FixedArtifactId fa_id)
{
    if (ArtifactRecords::get_instance().get_generated(fa_id)) {
        return false;
    }

    return create_named_art(player_ptr, fa_id, md_ptr->md_y, md_ptr->md_x);
}

static tl::optional<short> drop_dungeon_final_artifact(PlayerType *player_ptr, MonsterDeath *md_ptr)
{
    const auto &dungeon = player_ptr->current_floor_ptr->get_dungeon_definition();
    const auto has_reward = dungeon.final_object > 0;
    const auto bi_id = has_reward ? dungeon.final_object : BaseitemList::get_instance().lookup_baseitem_id({ ItemKindType::SCROLL, SV_SCROLL_ACQUIREMENT });
    if (dungeon.final_artifact == FixedArtifactId::NONE) {
        return bi_id;
    }

    const auto fa_id = dungeon.final_artifact;
    if (ArtifactRecords::get_instance().get_generated(fa_id)) {
        return bi_id;
    }

    create_named_art(player_ptr, fa_id, md_ptr->md_y, md_ptr->md_x);
    return dungeon.final_object ? tl::make_optional<short>(bi_id) : tl::nullopt;
}

static void drop_artifacts(PlayerType *player_ptr, MonsterDeath *md_ptr)
{
    if (!md_ptr->drop_chosen_item) {
        return;
    }

    drop_artifact_from_unique(player_ptr, md_ptr);
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto &dungeon = floor.get_dungeon_definition();
    if (md_ptr->monrace->misc_flags.has_not(MonsterMiscType::GUARDIAN) || (dungeon.final_guardian != md_ptr->m_ptr->r_idx)) {
        return;
    }

    const auto bi_id = drop_dungeon_final_artifact(player_ptr, md_ptr);
    if (bi_id) {
        ItemEntity item(*bi_id);
        ItemMagicApplier(player_ptr, &item, floor.object_level, AM_NO_FIXED_ART | AM_GOOD).execute();
        (void)drop_near(player_ptr, item, md_ptr->get_position());
    }

    msg_print(_("あなたは{}を制覇した！", "You have conquered {}!"), dungeon.name);
}

static void decide_drop_quality(MonsterDeath *md_ptr)
{
    md_ptr->mo_mode = 0L;
    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_GOOD)) {
        md_ptr->mo_mode |= AM_GOOD;
    }

    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_GREAT)) {
        md_ptr->mo_mode |= (AM_GOOD | AM_GREAT);
    }
}

static int decide_drop_numbers(MonsterDeath *md_ptr, const bool drop_item, const bool inside_arena)
{
    int drop_numbers = 0;
    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_60) && evaluate_percent(60)) {
        drop_numbers++;
    }

    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_90) && evaluate_percent(90)) {
        drop_numbers++;
    }

    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_1D2)) {
        drop_numbers += Dice::roll(1, 2);
    }

    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_2D2)) {
        drop_numbers += Dice::roll(2, 2);
    }

    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_3D2)) {
        drop_numbers += Dice::roll(3, 2);
    }

    if (md_ptr->monrace->drop_flags.has(MonsterDropType::DROP_4D2)) {
        drop_numbers += Dice::roll(4, 2);
    }

    if (md_ptr->cloned && md_ptr->monrace->kind_flags.has_not(MonsterKindType::UNIQUE)) {
        drop_numbers = 0;
    }

    if (md_ptr->m_ptr->is_pet() || AngbandSystem::get_instance().is_phase_out() || inside_arena) {
        drop_numbers = 0;
    }

    if (!drop_item && !md_ptr->monrace->symbol_char_is_any_of("$")) {
        drop_numbers = 0;
    }

    const auto kills_this_game = md_ptr->m_ptr->get_record().get_kills_this_game();
    if (md_ptr->monrace->misc_flags.has(MonsterMiscType::MULTIPLY) && (kills_this_game > 1024)) {
        drop_numbers = 0;
    }

    return drop_numbers;
}

static void drop_items_golds(PlayerType *player_ptr, MonsterDeath *md_ptr, int drop_numbers)
{
    auto dump_item = 0;
    auto dump_gold = 0;
    auto &floor = *player_ptr->current_floor_ptr;
    const auto &monraces = MonraceList::get_instance();
    for (auto i = 0; i < drop_numbers; i++) {
        if (md_ptr->do_gold && (!md_ptr->do_item || one_in_(2))) {
            const auto &monrace = monraces.get_monrace(md_ptr->m_ptr->r_idx);
            const auto bi_key = BaseitemMonraceService::lookup_fixed_gold_drop(monrace.drop_flags);
            auto item = floor.make_gold(bi_key);
            (void)drop_near(player_ptr, item, md_ptr->get_position());
            dump_gold++;
        } else {
            if (auto item = make_object(player_ptr, md_ptr->mo_mode)) {
                (void)drop_near(player_ptr, *item, md_ptr->get_position());
                dump_item++;
            }
        }
    }

    floor.object_level = floor.base_level;
    auto visible = md_ptr->m_ptr->ml && !player_ptr->effects()->hallucination().is_active();
    visible |= (md_ptr->monrace->kind_flags.has(MonsterKindType::UNIQUE));
    if (visible && (dump_item || dump_gold)) {
        md_ptr->m_ptr->make_lore_treasure(dump_item, dump_gold);
    }
}

/*!
 * @brief 最終ボス(混沌のサーペント)を倒したときの処理
 * @param player_ptr プレイヤー情報への参照ポインタ
 */
static void on_defeat_last_boss(PlayerType *player_ptr)
{
    AngbandWorld::get_instance().total_winner = true;
    InnerGameData::get_instance().add_winner_class(player_ptr->pclass);
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TITLE);
    play_music(TerminalRequest::MUSIC_BASIC, MUSIC_BASIC_FINAL_QUEST_CLEAR);
    exe_write_diary(*player_ptr->current_floor_ptr, DiaryKind::DESCRIPTION, 0, _("見事に変愚蛮怒の勝利者となった！", "finally became *WINNER* of Hengband!"));
    patron_list[player_ptr->chaos_patron].admire(player_ptr);
    msg_print(_("*** おめでとう ***", "*** CONGRATULATIONS ***"));
    msg_print(_("あなたはゲームをコンプリートしました。", "You have won the game!"));
    msg_print(_("準備が整ったら引退(自殺コマンド)しても結構です。", "You may retire (commit suicide) when you are ready."));
}

/*!
 * @brief モンスターが死亡した時の処理 /
 * Handle the "death" of a monster.
 * @param m_idx 死亡したモンスターのID
 * @param drop_item TRUEならばモンスターのドロップ処理を行う
 * @param type ラストアタックの属性 (単一属性)
 */
void monster_death(PlayerType *player_ptr, MONSTER_IDX m_idx, bool drop_item, AttributeType type)
{
    AttributeFlags flags;
    flags.clear();
    flags.set(type);
    monster_death(player_ptr, m_idx, drop_item, flags);
}

/*!
 * @brief モンスターが死亡した時の処理 /
 * Handle the "death" of a monster.
 * @param m_idx 死亡したモンスターのID
 * @param drop_item TRUEならばモンスターのドロップ処理を行う
 * @param attribute_flags ラストアタックの属性 (複数属性)
 * @details
 * <pre>
 * Disperse treasures centered at the monster location based on the
 * various flags contained in the monster flags fields.
 * Check for "Quest" completion when a quest monster is killed.
 * Note that only the player can induce "monster_death()" on Uniques.
 * Thus (for now) all Quest monsters should be Uniques.
 * Note that monsters can now carry objects, and when a monster dies,
 * it drops all of its objects, which may disappear in crowded rooms.
 * </pre>
 */
void monster_death(PlayerType *player_ptr, MONSTER_IDX m_idx, bool drop_item, AttributeFlags attribute_flags)
{
    auto &floor = *player_ptr->current_floor_ptr;
    MonsterDeath md(floor, m_idx, drop_item);
    auto &world = AngbandWorld::get_instance();
    if ((world.timewalk_m_idx > 0) && world.timewalk_m_idx == m_idx) {
        world.timewalk_m_idx = 0;
    }

    // プレイヤーしかユニークを倒せないのでここで時間を記録
    if (md.monrace->kind_flags.has(MonsterKindType::UNIQUE) && md.m_ptr->mflag2.has_not(MonsterConstantFlagType::CLONED)) {
        world.play_time.update();
        auto &record = md.m_ptr->get_record();
        record.set_defeat_time(world.play_time.elapsed_sec());
        record.set_defeat_level(PlayerLevel::get_instance().current());
    }

    if (md.monrace->brightness_flags.has_any_of(ld_mask)) {
        DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::MONSTER_LITE);
    }

    write_pet_death(player_ptr, &md);
    on_dead_explosion(player_ptr, &md);
    if (md.m_ptr->mflag2.has(MonsterConstantFlagType::CHAMELEON)) {
        md.m_ptr->reset_chameleon_polymorph();
        md.monrace = md.m_ptr->get_monrace_shared();
    }

    QuestCompletionChecker(player_ptr, *md.m_ptr).complete();
    on_defeat_arena_monster(player_ptr, &md);
    if (md.m_ptr->is_riding() && process_fall_off_horse(player_ptr, -1, false)) {
        msg_print(_("地面に落とされた。", "You have fallen from the pet you were riding."));
    }

    drop_corpse(player_ptr, &md);
    monster_drop_carried_objects(player_ptr, *md.m_ptr);
    decide_drop_quality(&md);
    switch_special_death(player_ptr, &md, attribute_flags);
    drop_artifacts(player_ptr, &md);
    const auto drop_numbers = decide_drop_numbers(&md, drop_item, floor.inside_arena);
    floor.object_level = (floor.dun_level + md.monrace->level) / 2;
    drop_items_golds(player_ptr, &md, drop_numbers);
    if ((md.monrace->misc_flags.has_not(MonsterMiscType::QUESTOR)) || AngbandSystem::get_instance().is_phase_out() || (md.m_ptr->r_idx != MonraceId::SERPENT) || md.cloned) {
        return;
    }

    on_defeat_last_boss(player_ptr);
}
