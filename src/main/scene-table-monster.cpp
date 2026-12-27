/*!
 * @file scene-table-monster.cpp
 * @brief モンスターの遭遇状況に応じたBGM設定処理実装
 */

#include "main/scene-table-monster.h"
#include "dungeon/quest.h"
#include "main/music-definitions-table.h"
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
#include <memory>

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

struct scene_monster_info {
    MONSTER_IDX m_idx = 0;
    std::shared_ptr<const MonraceDefinition> apparent_monrace;
    GAME_TURN last_seen = 0; //!< 最後に対象モンスター見たゲームターン
    uint32_t mute_until = 0; //!< この時間に到達するまでモンスターBGMは設定しない
};

scene_monster_info scene_target_monster;
}

void clear_scene_target_monster()
{
    scene_target_monster.apparent_monrace = nullptr;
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
 * @brief モンスターBGMの制限期間を設定する
 * @details 指定の時間が経過するまでモンスターBGMの再生を制限する
 * @param msec 制限する時間（秒）
 */
void set_temp_mute_scene_monster(int sec)
{
    scene_target_monster.mute_until = (uint32_t)time(nullptr) + sec;
}

/*!
 * @brief モンスターBGMの制限期間か判定する
 * @details ダンジョンターン数がscene_target_monster.mute_untilの値になるまで制限期間。
 * @return モンスターBGMの制限期間の場合trueを返す
 */
inline static bool can_mute_scene_monster()
{
    return scene_target_monster.mute_until > time(nullptr);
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
static bool is_high_rate(const FloorType &floor, MONSTER_IDX m_idx1, MONSTER_IDX m_idx2)
{
    // FIXME 視界内モンスターリストの比較関数と同じ処理
    const auto &monster1 = floor.m_list[m_idx1];
    const auto &monster2 = floor.m_list[m_idx2];
    const auto &apparent_monrace1 = monster1.get_apparent_monrace();
    const auto &apparent_monrace2 = monster2.get_apparent_monrace();
    const auto killed1 = monster1.get_apparent_record().has_been_killed();
    const auto killed2 = monster2.get_apparent_record().has_been_killed();

    /* Unique monsters first */
    if (apparent_monrace1.kind_flags.has(MonsterKindType::UNIQUE) != apparent_monrace2.kind_flags.has(MonsterKindType::UNIQUE)) {
        return apparent_monrace1.kind_flags.has(MonsterKindType::UNIQUE);
    }

    /* Shadowers first (あやしい影) */
    if (monster1.mflag2.has(MonsterConstantFlagType::KAGE) != monster2.mflag2.has(MonsterConstantFlagType::KAGE)) {
        return monster1.mflag2.has(MonsterConstantFlagType::KAGE);
    }

    /* Unknown monsters first */
    if (killed1 != killed2) {
        return !killed1;
    }

    /* Higher level monsters first (if known) */
    if (killed1 && killed2 && apparent_monrace1.level != apparent_monrace2.level) {
        return apparent_monrace1.level > apparent_monrace2.level;
    }

    /* Sort by index if all conditions are same */
    return monster1.ap_r_idx > monster2.ap_r_idx;
}

/*!
 * @brief BGM対象モンスター更新処理
 * @details 現在の対象と対象候補が同一モンスターの場合、最後に見たゲームターン情報を更新する。
 * 対象候補が現在の対象よりも上位であれば対象を入れ替える。
 * ユニーク、あやしい影、未知のモンスター、レベルの高さ、モンスターIDで優先を付ける。
 * @param floor 今いるフロア
 * @param m_idx BGM対象候補のモンスター
 */
static void update_target_monster(const FloorType &floor, MONSTER_IDX m_idx)
{
    if (scene_target_monster.apparent_monrace && (scene_target_monster.m_idx == m_idx)) {
        // 同一モンスター。最後に見たゲームターンを更新。
        scene_target_monster.last_seen = get_game_turn();
    } else {
        bool do_dwap = false;
        if (!scene_target_monster.apparent_monrace) {
            // 空席
            do_dwap = true;
        } else if (is_high_rate(floor, m_idx, scene_target_monster.m_idx)) {
            // 入れ替え
            do_dwap = true;
        }

        if (do_dwap) {
            const auto &monster = floor.m_list[m_idx];
            scene_target_monster.m_idx = m_idx;
            scene_target_monster.apparent_monrace = monster.get_apparent_monrace_shared();
            scene_target_monster.last_seen = get_game_turn();
        }
    }
}

/*!
 * @brief あやしい影か、見かけのモンスターIDで選曲する
 * @param floor 今いるフロア
 * @param value 選曲結果
 * @return 選曲したならば true
 */
static bool scene_monster(const FloorType &floor, scene_type &value)
{
    const auto &monster = floor.m_list[scene_target_monster.m_idx];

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
 * @param value 選曲結果
 * @return ユニークならば true
 */
static bool scene_unique(const FloorType &, scene_type &value)
{
    if (scene_target_monster.apparent_monrace->kind_flags.has(MonsterKindType::UNIQUE)) {
        value.type = enum2i(TerminalRequest::MUSIC_BASIC);
        value.val = MUSIC_BASIC_UNIQUE;
        return true;
    }

    return false;
}

/*!
 * @brief まだ倒していないモンスターなら未知の曲を選ぶ
 * @param floor 今いるフロア
 * @param value 選曲結果
 * @return 未撃破ならば true
 */
static bool scene_unknown(const FloorType &floor, scene_type &value)
{
    const auto &monster = floor.m_list[scene_target_monster.m_idx];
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
 * @param value 選曲結果
 * @return 条件を満たすならば true
 */
static bool scene_high_level(const FloorType &floor, scene_type &value)
{
    const auto &monster = floor.m_list[scene_target_monster.m_idx];
    if (monster.get_apparent_record().has_been_killed() && (scene_target_monster.apparent_monrace->level >= PlayerLevel::get_instance().current())) {
        value.type = enum2i(TerminalRequest::MUSIC_BASIC);
        value.val = MUSIC_BASIC_HIGHER_LEVEL_MONSTER;
        return true;
    }

    return false;
}

/*!
 * @brief 指定した選曲枠の曲を決める
 * @param floor 今いるフロア
 * @param music 選曲枠
 * @param value 選曲結果
 * @return 選曲したならば true
 */
static bool select_scene_monster_music(const FloorType &floor, SceneMonsterMusic music, scene_type &value)
{
    switch (music) {
    case SceneMonsterMusic::SHADOW_OR_ID:
        return scene_monster(floor, value);
    case SceneMonsterMusic::UNIQUE:
        return scene_unique(floor, value);
    case SceneMonsterMusic::UNKNOWN:
        return scene_unknown(floor, value);
    case SceneMonsterMusic::HIGH_LEVEL:
        return scene_high_level(floor, value);
    default:
        return false;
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
    const bool mute = can_mute_scene_monster();

    if (mute) {
        // モンスターBGM制限中
        clear_scene_target_monster();
    } else {
        if (scene_target_monster.apparent_monrace) {
            // BGM対象から外すチェック
            if (get_game_turn() - scene_target_monster.last_seen >= 200) {
                // 最後に見かけてから一定のゲームターンが経過した場合、BGM対象から外す
                clear_scene_target_monster();
            } else {
                const auto &monster = floor.m_list[scene_target_monster.m_idx];
                if (monster.get_apparent_monrace_shared() != scene_target_monster.apparent_monrace) {
                    // 死亡、チェンジモンスター、etc.
                    clear_scene_target_monster();
                }
            }
        }

        if (!monster_list.empty()) {
            // 現在のBGM対象とモンスターリスト先頭を比較し、上位をBGM対象に設定する
            update_target_monster(floor, monster_list.front());
        }
    }

    if (scene_target_monster.apparent_monrace) {
        // BGM対象の条件で選曲リストを設定する
        for (const auto music : SCENE_MONSTER_MUSIC_RANGE) {
            scene_type &item = list[from_index];
            if (!select_scene_monster_music(floor, music, item)) {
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
