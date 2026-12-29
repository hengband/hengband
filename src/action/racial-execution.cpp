/*!
 * @file racial-execution.cpp
 * @brief レイシャルパワー実行処理実装
 */

#include "action/racial-execution.h"
#include "action/action-limited.h"
#include "core/asking-player.h"
#include "game-option/disturbance-options.h"
#include "player-info/race-info.h"
#include "player-status/player-energy.h"
#include "racial/racial-switcher.h"
#include "racial/racial-util.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "timed-effect/timed-effects.h"
#include "view/display-messages.h"
#include <algorithm>

namespace {
/*!
 * @brief レイシャル・パワーの発動の難易度を計算する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param rpi 発動したいレイシャル・パワー情報
 * @return 難易度。必ず成功するパワーは 0、それ以外は 5 以上
 * @details 一覧に表示する失敗率と実際の成否の判定の両方で使い、両者の値をそろえる。
 */
int calc_racial_power_difficulty(PlayerType *player_ptr, const rpi_type &rpi)
{
    const auto player_level = PlayerLevel::get_instance().current();
    int difficulty = rpi.fail;
    if (difficulty == 0) {
        return 0;
    }

    const auto &player_stun = player_ptr->effects()->stun();
    if (player_stun.is_active()) {
        difficulty += player_stun.current();
    } else if (player_level > rpi.min_level) {
        difficulty -= std::min((player_level - rpi.min_level) / 3, 10);
    }

    return std::max(difficulty, 5);
}
}

/*!
 * @brief レイシャル・パワー発動処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param command 発動するレイシャルのID
 * @return 処理を実際に実行した場合はTRUE、キャンセルした場合FALSEを返す。
 */
bool exe_racial_power(PlayerType *player_ptr, const int32_t command)
{
    if (command <= -3) {
        return switch_class_racial_execution(player_ptr, command);
    }

    if (player_ptr->mimic_form != MimicKindType::NONE) {
        return switch_mimic_racial_execution(player_ptr);
    }

    return switch_race_racial_execution(player_ptr, command);
}

/*!
 * @brief レイシャル・パワーの発動成功率を計算する / Returns the chance to activate a racial power/mutation
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param rpi_ptr 発動したいレイシャル・パワー情報の構造体参照ポインタ
 * @return 成功率(%)を返す
 */
PERCENTAGE racial_chance(PlayerType *player_ptr, rpi_type *rpi_ptr)
{
    if ((PlayerLevel::get_instance().current() < rpi_ptr->min_level) || player_ptr->effects()->confusion().is_active()) {
        return 0;
    }

    auto difficulty = calc_racial_power_difficulty(player_ptr, *rpi_ptr);
    if (difficulty == 0) {
        return 100;
    }

    difficulty = difficulty / 2;
    const auto stat = player_ptr->stat_cur[rpi_ptr->stat];
    auto sum = 0;
    for (auto i = 1; i <= stat; i++) {
        int val = i - difficulty;
        if (val > 0) {
            sum += (val <= difficulty) ? val : difficulty;
        }
    }

    if (difficulty == 0) {
        return 100;
    } else {
        return ((sum * 100) / difficulty) / stat;
    }
}

/*!
 * @brief レイシャル・パワーの発動の判定処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param rpi_ptr 発動したいレイシャル・パワー情報の構造体参照ポインタ
 * @return racial_level_check_result
 */
racial_level_check_result check_racial_level(PlayerType *player_ptr, rpi_type *rpi_ptr)
{
    int min_level = rpi_ptr->min_level;
    int use_stat = rpi_ptr->stat;
    int use_hp = 0;
    rpi_ptr->racial_cost = rpi_ptr->cost;
    if (player_ptr->csp < rpi_ptr->racial_cost) {
        use_hp = rpi_ptr->racial_cost - player_ptr->csp;
    }

    PlayerEnergy energy(player_ptr);
    if (PlayerLevel::get_instance().current() < min_level) {
        msg_print(_("この能力を使用するにはレベル {} に達していなければなりません。", "You need to attain level {} to use this power."), min_level);
        energy.reset_player_turn();
        return RACIAL_CANCEL;
    }

    if (cmd_limit_confused(player_ptr)) {
        energy.reset_player_turn();
        return RACIAL_CANCEL;
    } else if (player_ptr->chp < use_hp) {
        if (!input_check(_("本当に今の衰弱した状態でこの能力を使いますか？", "Really use the power in your weakened state? "))) {
            energy.reset_player_turn();
            return RACIAL_CANCEL;
        }
    }

    const auto difficulty = calc_racial_power_difficulty(player_ptr, *rpi_ptr);
    energy.set_player_turn_energy(100);
    const auto stat_roll = randint1(player_ptr->stat_cur[use_stat]);
    const auto difficulty_roll = (difficulty / 2) + randint1(difficulty / 2);
    if (stat_roll >= difficulty_roll) {
        return RACIAL_SUCCESS;
    }

    if (flush_failure) {
        flush();
    }

    msg_print(_("充分に集中できなかった。", "You've failed to concentrate hard enough."));
    return RACIAL_FAILURE;
}
