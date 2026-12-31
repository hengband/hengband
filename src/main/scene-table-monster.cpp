/*!
 * @file scene-table-monster.cpp
 * @brief モンスターの遭遇状況に応じたBGM設定処理実装
 */

#include "main/scene-table-monster.h"
#include "main/music-definitions-table.h"
#include "main/scene-monster-mute.h"
#include "main/scene-monster-rank.h"
#include "main/scene-monster-target.h"
#include "system/floor/floor-info.h"
#include "system/inner-game-data.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "system/player/player-level.h"
#include "term/terminal-request.h"
#include "util/enum-converter.h"
#include "util/enum-range.h"
#include "world/world.h"
#include <ctime>

namespace {
/*!
 * @brief モンスターBGMの選曲枠。列挙の順が優先順で、先頭ほど優先する
 */
enum class SceneMonsterMusic {
    SHADOW_OR_ID,
    UNIQUE,
    UNKNOWN,
    HIGH_LEVEL,
    MAX,
};

constexpr auto SCENE_MONSTER_MUSIC_RANGE = EnumRange(SceneMonsterMusic::SHADOW_OR_ID, SceneMonsterMusic::MAX);
}

static int get_game_turn()
{
    const auto turns = AngbandWorld::get_instance().game_turn;
    if (turns == InnerGameData::get_instance().get_game_turn_limit()) {
        return 0;
    }

    return turns;
}

/*!
 * @brief フロア上のモンスターからBGMの優先比較の材料を作る
 * @param floor 今いるフロア
 * @param monster_index フロア内インデックス
 * @return 優先比較の材料
 */
static MonsterSceneRank make_scene_rank(const FloorType &floor, int monster_index)
{
    const auto &monster = floor.m_list[monster_index];
    const auto &apparent = monster.get_apparent_monrace();
    const auto is_unique = apparent.kind_flags.has(MonsterKindType::UNIQUE);
    const auto is_shadower = monster.mflag2.has(MonsterConstantFlagType::KAGE);
    const auto has_been_killed = monster.get_apparent_record().has_been_killed();
    const auto level = apparent.level;
    const auto apparent_monrace_id = monster.ap_r_idx;
    return MonsterSceneRank(is_unique, is_shadower, has_been_killed, level, apparent_monrace_id);
}

/*!
 * @brief モンスターの優先判定
 * @details ユニーク、あやしい影、未知のモンスター、レベルの高さ、モンスターIDで優先を付ける。
 * @param floor 今いるフロア
 * @param m_idx1 モンスターA（新参）
 * @param m_idx2 モンスターB（現対象）
 * @retval true モンスターAが優先
 * @retval false モンスターBが優先
 */
static bool is_high_rate(const FloorType &floor, int m_idx1, int m_idx2)
{
    const auto candidate = make_scene_rank(floor, m_idx1);
    const auto current = make_scene_rank(floor, m_idx2);
    return candidate.outranks(current);
}

/*!
 * @brief BGM対象モンスター更新処理
 * @details 現在の対象と対象候補が同一モンスターの場合、最後に見たゲームターン情報を更新する。
 * 対象候補が現在の対象よりも上位であれば対象を入れ替える。
 * ユニーク、あやしい影、未知のモンスター、レベルの高さ、モンスターIDで優先を付ける。
 * @param floor 今いるフロア
 * @param target モンスターBGMの対象
 * @param m_idx BGM対象候補のモンスター
 */
static void update_target_monster(const FloorType &floor, SceneMonsterTarget &target, MONSTER_IDX m_idx)
{
    if (target.matches(m_idx)) {
        target.note_seen(get_game_turn());
        return;
    }

    if (target.has_target() && !is_high_rate(floor, m_idx, target.monster_index())) {
        return;
    }

    const auto &monster = floor.m_list[m_idx];
    target.adopt(m_idx, monster.get_apparent_monrace_shared(), get_game_turn());
}

/*!
 * @brief あやしい影か、見かけのモンスターIDで選曲する
 * @param floor 今いるフロア
 * @param target モンスターBGMの対象
 * @param value 選曲結果
 * @return 選曲したならば true
 */
static bool scene_monster(const FloorType &floor, const SceneMonsterTarget &target, scene_type &value)
{
    const auto &monster = floor.m_list[target.monster_index()];

    if (monster.mflag2.has(MonsterConstantFlagType::KAGE)) {
        value.type = enum2i(TerminalRequest::MUSIC_BASIC);
        value.val = MUSIC_BASIC_SHADOWER;
        return true;
    } else {
        value.type = enum2i(TerminalRequest::MUSIC_MONSTER);
        value.val = enum2i(monster.ap_r_idx);
        return true;
    }
}

/*!
 * @brief ユニークモンスターなら専用の曲を選ぶ
 * @param target モンスターBGMの対象
 * @param value 選曲結果
 * @return ユニークならば true
 */
static bool scene_unique(const FloorType &, const SceneMonsterTarget &target, scene_type &value)
{
    if (target.is_apparent_unique()) {
        value.type = enum2i(TerminalRequest::MUSIC_BASIC);
        value.val = MUSIC_BASIC_UNIQUE;
        return true;
    }

    return false;
}

/*!
 * @brief まだ倒していないモンスターなら未知の曲を選ぶ
 * @param floor 今いるフロア
 * @param target モンスターBGMの対象
 * @param value 選曲結果
 * @return 未撃破ならば true
 */
static bool scene_unknown(const FloorType &floor, const SceneMonsterTarget &target, scene_type &value)
{
    const auto &monster = floor.m_list[target.monster_index()];
    if (!monster.get_apparent_record().has_been_killed()) {
        value.type = enum2i(TerminalRequest::MUSIC_BASIC);
        value.val = MUSIC_BASIC_UNKNOWN_MONSTER;
        return true;
    }

    return false;
}

/*!
 * @brief 倒したことがあり、今のレベル以上のモンスターなら高レベルの曲を選ぶ
 * @param floor 今いるフロア
 * @param target モンスターBGMの対象
 * @param value 選曲結果
 * @return 条件を満たすならば true
 */
static bool scene_high_level(const FloorType &floor, const SceneMonsterTarget &target, scene_type &value)
{
    const auto &monster = floor.m_list[target.monster_index()];
    if (monster.get_apparent_record().has_been_killed() && target.apparent_level_reaches(PlayerLevel::get_instance().current())) {
        value.type = enum2i(TerminalRequest::MUSIC_BASIC);
        value.val = MUSIC_BASIC_HIGHER_LEVEL_MONSTER;
        return true;
    }

    return false;
}

/*!
 * @brief 指定した選曲枠の曲を決める
 * @param floor 今いるフロア
 * @param target モンスターBGMの対象
 * @param music 選曲枠
 * @param value 選曲結果
 * @return 選曲したならば true
 */
static bool select_scene_monster_music(const FloorType &floor, const SceneMonsterTarget &target, SceneMonsterMusic music, scene_type &value)
{
    switch (music) {
    case SceneMonsterMusic::SHADOW_OR_ID:
        return scene_monster(floor, target, value);
    case SceneMonsterMusic::UNIQUE:
        return scene_unique(floor, target, value);
    case SceneMonsterMusic::UNKNOWN:
        return scene_unknown(floor, target, value);
    case SceneMonsterMusic::HIGH_LEVEL:
        return scene_high_level(floor, target, value);
    default:
        return false;
    }
}

/*!
 * @brief 見ていないか、見かけが変わった対象を外す
 * @param floor 今いるフロア
 * @param target モンスターBGMの対象
 */
static void forget_stale_target(const FloorType &floor, SceneMonsterTarget &target)
{
    if (!target.has_target()) {
        return;
    }

    const auto turn = get_game_turn();
    if (target.unseen_long_enough(turn)) {
        target.clear();
        return;
    }

    const auto &monster = floor.m_list[target.monster_index()];
    // 死亡やチェンジモンスターで、見かけの種族が別の実体になっている
    if (target.appearance_differs(monster.get_apparent_monrace_shared())) {
        target.clear();
    }
}

int get_scene_monster_count()
{
    return static_cast<int>(SCENE_MONSTER_MUSIC_RANGE.size());
}

/*!
 * @brief 現在の条件でモンスターのBGM選曲をリストに設定する。
 * @details リストのfrom_indexの位置から、get_scene_monster_count()で得られる個数分設定する。
 * 視界内モンスターリスト先頭のモンスターを記憶し、以前のモンスターと比較してより上位のモンスターをBGM選曲の対象とする。
 * 記憶したモンスターが視界内に存在しない場合、一定のゲームターン経過で忘れる。
 * @param floor 今いるフロア
 * @param monster_list 視界内モンスターリスト
 * @param list BGM選曲リスト
 * @param from_index リストの更新開始位置
 */
void refresh_scene_monster(const FloorType &floor, const std::vector<MONSTER_IDX> &monster_list, scene_type_list &list, int from_index)
{
    auto &target = SceneMonsterTarget::get_instance();
    const auto muted = SceneMonsterMute::get_instance().is_muted(time(nullptr));

    if (muted) {
        // モンスターBGM制限中
        target.clear();
    } else {
        forget_stale_target(floor, target);
        if (!monster_list.empty()) {
            // 現在のBGM対象とモンスターリスト先頭を比較し、上位をBGM対象に設定する
            update_target_monster(floor, target, monster_list.front());
        }
    }

    if (target.has_target()) {
        // BGM対象の条件で選曲リストを設定する
        for (const auto music : SCENE_MONSTER_MUSIC_RANGE) {
            scene_type &item = list[from_index];
            if (!select_scene_monster_music(floor, target, music, item)) {
                // Note -- 特に定義を設けていないが、type = 0は無効な値とする。
                item.type = 0;
                item.val = 0;
            }
            ++from_index;
        }
    } else {
        // BGM対象なしの場合は0で埋める
        const int count = get_scene_monster_count();
        for (int i = 0; i < count; i++) {
            scene_type &item = list[from_index + i];
            // Note -- 特に定義を設けていないが、type = 0は無効な値とする。
            item.type = 0;
            item.val = 0;
        }
    }
}
