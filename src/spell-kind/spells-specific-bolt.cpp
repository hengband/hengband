#include "spell-kind/spells-specific-bolt.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "floor/geometry.h"
#include "spell-kind/spells-launcher.h"
#include "system/player-type-definition.h"
#include "system/player/player-level.h"

/*!
 * @brief 衰弱ボルト処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param dir 方向(5ならばグローバル変数 target_col/target_row の座標を目標にする)
 * @param dam 威力
 * @return 作用が実際にあった場合TRUEを返す
 */
bool hypodynamic_bolt(PlayerType *player_ptr, const Direction &dir, int dam)
{
    BIT_FLAGS flg = PROJECT_STOP | PROJECT_KILL | PROJECT_REFLECTABLE;
    return project_hook(player_ptr, AttributeType::HYPODYNAMIA, dir, dam, flg);
}

/*!
 * @brief 死の光線処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param dir 方向(5ならばグローバル変数 target_col/target_row の座標を目標にする)
 * @return 作用が実際にあった場合TRUEを返す
 * @details 効力は今のレベルの 200 倍
 */
bool death_ray(PlayerType *player_ptr, const Direction &dir)
{
    BIT_FLAGS flg = PROJECT_STOP | PROJECT_KILL | PROJECT_REFLECTABLE;
    const auto player_level = PlayerLevel::get_instance().current();
    return project_hook(player_ptr, AttributeType::DEATH_RAY, dir, player_level * 200, flg);
}
