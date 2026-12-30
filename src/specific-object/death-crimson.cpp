#include "specific-object/death-crimson.h"
#include "artifact/fixed-art-types.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "floor/geometry.h"
#include "player-base/player-class.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "target/target-checker.h"
#include "target/target-getter.h"
#include "view/display-messages.h"

/*!
 * @brief クリムゾンを発射する / Fire Crimson, evoluting gun.
 @ @param player_ptr プレイヤーへの参照ポインタ
 * @return キャンセルした場合 false.
 * @details
 * Need to analyze size of the window.
 * Need more color coding.
 */
static bool fire_crimson(PlayerType *player_ptr)
{
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    const auto [ty, tx] = dir.get_target_position(player_ptr->get_position(), 99);

    const auto shot_count_level = PlayerLevel::get_instance().current();
    int num = 1;
    if (PlayerClass(player_ptr).equals(PlayerClassType::ARCHER)) {
        if (shot_count_level >= 10) {
            num++;
        }

        if (shot_count_level >= 30) {
            num++;
        }

        if (shot_count_level >= 45) {
            num++;
        }
    }

    BIT_FLAGS flg = PROJECT_STOP | PROJECT_GRID | PROJECT_ITEM | PROJECT_KILL;
    for (int i = 0; i < num; i++) {
        const auto player_level = PlayerLevel::get_instance().current();
        (void)project(player_ptr, 0, player_level / 20 + 1, ty, tx, player_level * player_level * 6 / 50, AttributeType::ROCKET, flg);
    }

    return true;
}

bool activate_crimson(PlayerType *player_ptr, ItemEntity &item)
{
    if (!item.is_specific_artifact(FixedArtifactId::CRIMSON)) {
        return false;
    }

    msg_print(_("せっかくだから『クリムゾン』をぶっぱなすぜ！", "I'll fire CRIMSON! SEKKAKUDAKARA!"));
    return fire_crimson(player_ptr);
}
