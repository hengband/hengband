#include "racial/racial-balrog.h"
#include "effect/attribute-types.h"
#include "player/player-status.h"
#include "spell-kind/spells-launcher.h"
#include "system/player-type-definition.h"
#include "target/target-getter.h"
#include "view/display-messages.h"

bool demonic_breath(PlayerType *player_ptr)
{
    const auto player_level = PlayerLevel::get_instance().current();
    AttributeType type = (one_in_(2) ? AttributeType::NETHER : AttributeType::FIRE);
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }
    stop_mouth(player_ptr);
    msg_print(_("あなたは{}のブレスを吐いた。", "You breathe {}."), ((type == AttributeType::NETHER) ? _("地獄", "nether") : _("火炎", "fire")));
    fire_breath(player_ptr, type, dir, player_level * 3, (player_level / 15) + 1);
    return true;
}
