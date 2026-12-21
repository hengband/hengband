/*!
 * @file melee-attack-result.h
 * @date 2026/12/20
 * @brief プレイヤーの近接攻撃が、攻撃を受けたモンスターにもたらした結果
 */

#pragma once

struct MeleeAttackResult {
    bool fear = false; //!< 最後に与えたダメージで、モンスターが恐怖したか
    bool mdeath = false; //!< モンスターが死亡したか
};
