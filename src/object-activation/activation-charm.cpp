#include "object-activation/activation-charm.h"
#include "spell-kind/spells-charm.h"
#include "spell-kind/spells-sight.h"
#include "system/player-type-definition.h"
#include "target/target-getter.h"

bool activate_charm_animal(PlayerType *player_ptr)
{
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    (void)charm_animal(player_ptr, dir, PlayerLevel::get_instance().current());
    return true;
}

bool activate_charm_undead(PlayerType *player_ptr)
{
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    (void)control_one_undead(player_ptr, dir, PlayerLevel::get_instance().current());
    return true;
}

bool activate_charm_other(PlayerType *player_ptr)
{
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    (void)charm_monster(player_ptr, dir, PlayerLevel::get_instance().current() * 2);
    return true;
}

bool activate_charm_animals(PlayerType *player_ptr)
{
    (void)charm_animals(player_ptr, PlayerLevel::get_instance().current() * 2);
    return true;
}

bool activate_charm_others(PlayerType *player_ptr)
{
    (void)charm_monsters(player_ptr, PlayerLevel::get_instance().current() * 2);
    return true;
}
