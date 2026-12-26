/*!
 * @file wizard-game-modifier.cpp
 * @brief ゲーム属性を変更するデバッグコマンド
 */

#include "wizard/wizard-game-modifier.h"
#include "core/asking-player.h"
#include "dungeon/quest.h"
#include "io/input-key-requester.h"
#include "player-info/self-info.h"
#include "system/building-type-definition.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-records.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "util/bit-flags-calculator.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <array>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

void wiz_enter_quest(PlayerType *player_ptr);
void wiz_complete_quest(PlayerType *player_ptr);
void wiz_restore_monster_max_num(MonraceId monrace_id);

/*!
 * @brief ゲーム設定コマンド一覧表
 */
constexpr auto wizard_game_modifier_menu_table = std::to_array({
    std::make_tuple('t', _("プレイ時間変更", "Modify played time")),
    std::make_tuple('q', _("現在のクエストを完了", "Complete current quest")),
    std::make_tuple('Q', _("クエストに突入", "Enter quest")),
    std::make_tuple('u', _("ユニーク/ナズグルの生存数を復元", "Restore living info of unique/nazgul")),
    std::make_tuple('g', _("モンスター闘技場出場者更新", "Update gambling monster")),
});

/*!
 * @brief ゲーム設定コマンドの一覧を表示する
 */
static void display_wizard_game_modifier_menu()
{
    for (auto y = 1U; y <= wizard_game_modifier_menu_table.size(); y++) {
        term_erase(14, y, 64);
    }

    int r = 1;
    int c = 15;
    for (const auto &[symbol, desc] : wizard_game_modifier_menu_table) {
        std::stringstream ss;
        ss << symbol << ") " << desc;
        put_str(ss.str(), r++, c);
    }
}

/*!
 * @brief ゲーム設定コマンドの入力を受け付ける
 * @param player_ptr プレイヤーの情報へのポインタ
 */
void wizard_game_modifier(PlayerType *player_ptr)
{
    screen_save();
    display_wizard_game_modifier_menu();

    const auto command = input_command("Player Command: ");
    const auto cmd = command.value_or(ESCAPE);
    screen_load();

    switch (cmd) {
    case ESCAPE:
    case ' ':
    case '\n':
    case '\r':
        break;
    case 'g': {
        auto &melee_arena = MeleeArena::get_instance();
        melee_arena.update_gladiators(player_ptr);
        break;
    }
    case 'q':
        wiz_complete_quest(player_ptr);
        break;
    case 'Q':
        wiz_enter_quest(player_ptr);
        break;
    case 'u':
        wiz_restore_monster_max_num(i2enum<MonraceId>(command_arg));
        break;
    case 't':
        AngbandWorld::get_instance().set_gametime();
        break;
    }
}

/*!
 * @brief 指定したクエストに突入する
 * @param プレイヤーの情報へのポインタ
 */
void wiz_enter_quest(PlayerType *player_ptr)
{
    auto &quests = QuestList::get_instance();
    const auto quest_max = enum2i(quests.rbegin()->first);
    const auto quest_id = input_numerics("QuestID", 0, quest_max - 1, QuestId::NONE);
    if (!quest_id) {
        return;
    }

    player_ptr->current_floor_ptr->quest_number = *quest_id;
    // 旧 INIT_ASSIGN 相当: メタデータ確立と報酬解決 (Vault 等の報酬アーティファクト予約) を
    // status を TAKEN にする前 (UNTAKEN のうち) に行う。抜けると報酬セルが空のまま生成される。
    assign_json_quest_metadata(*quest_id);
    populate_quest_text_lines(*quest_id);
    auto &quest = quests.get_quest(*quest_id);
    quest.status = QuestStatusType::TAKEN;
    if (quest.dungeon == DungeonId::WILDERNESS) {
        exe_enter_quest(player_ptr, *quest_id);
    }
}

/*!
 * @brief 指定したクエストを完了させる
 * @param プレイヤーの情報へのポインタ
 */
void wiz_complete_quest(PlayerType *player_ptr)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    if (!floor.is_in_quest()) {
        msg_print("No current quest");
        msg_erase();
        return;
    }

    const auto &quests = QuestList::get_instance();
    if (quests.get_quest(floor.quest_number).status == QuestStatusType::TAKEN) {
        complete_quest(player_ptr, floor.quest_number);
    }
}

/*!
 * @brief 制限付きモンスターの出現数を戻し、倒した記録を消す
 * @param monrace_id 戻すモンスター種族ID
 * @details 出現数を戻すと、そのユニークモンスター、または NAZGUL フラグを持つモンスターは、再び出現できる状態に戻る。そのセーブデータにおける撃破数と撃破レベルと撃破時刻をリセットする。
 */
void wiz_restore_monster_max_num(MonraceId monrace_id)
{
    const auto &monraces = MonraceList::get_instance();
    if (!MonraceList::is_valid(monrace_id)) {
        const auto restore_monrace_id = input_numerics("MonsterID", 1, monraces.size() - 1, MonraceId::FILTHY_URCHIN);
        if (!restore_monrace_id) {
            return;
        }

        monrace_id = *restore_monrace_id;
    }

    const auto &monrace = monraces.get_monrace(monrace_id);
    tl::optional<int> max_num;
    if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
        max_num = MAX_UNIQUE_NUM;
    } else if (monrace.population_flags.has(MonsterPopulationType::NAZGUL)) {
        max_num = MAX_NAZGUL_NUM;
    }

    if (!max_num) {
        msg_print(_("出現数に制限がないモンスターです。", "This monster can appear any time."));
        msg_erase();
        return;
    }

    MonracePopulations::get_instance().get_population(monrace_id).set_max_number(*max_num);
    auto &record = MonraceRecords::get_instance().get_record(monrace_id);
    record.clear_defeat();
    record.clear_this_game_kills();

    std::stringstream ss;
    ss << monrace.name << _("の出現数を復元しました。", " can appear again now.");
    msg_print(ss.str());
    msg_erase();
}
