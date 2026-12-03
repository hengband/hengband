/*!
 * @brief スレイ・ブランドの倍率のテスト
 */

#include "combat/slaying.h"
#include "monster-race/race-kind-flags.h"
#include "object-enchant/tr-flags.h"
#include "object-enchant/tr-types.h"
#include <doctest/doctest.h>

TEST_CASE("get_slay_multiplier returns melee and shot multipliers")
{
    TrFlags flags;
    flags.set(TR_SLAY_ANIMAL);
    CHECK_EQ(get_slay_multiplier(flags, MonsterKindType::ANIMAL, SlayingAttackType::MELEE), MULTIPLY{ 25 });
    CHECK_EQ(get_slay_multiplier(flags, MonsterKindType::ANIMAL, SlayingAttackType::SHOT), MULTIPLY{ 17 });

    flags.set(TR_KILL_UNDEAD);
    CHECK_EQ(get_slay_multiplier(flags, MonsterKindType::UNDEAD, SlayingAttackType::MELEE), MULTIPLY{ 50 });
    CHECK_EQ(get_slay_multiplier(flags, MonsterKindType::UNDEAD, SlayingAttackType::SHOT), MULTIPLY{ 30 });
}

TEST_CASE("get_slay_multiplier prefers the kill flag over the slay flag")
{
    TrFlags flags;
    flags.set(TR_SLAY_EVIL);
    flags.set(TR_KILL_EVIL);
    CHECK_EQ(get_slay_multiplier(flags, MonsterKindType::EVIL, SlayingAttackType::MELEE), MULTIPLY{ 35 });
    CHECK_EQ(get_slay_multiplier(flags, MonsterKindType::EVIL, SlayingAttackType::SHOT), MULTIPLY{ 25 });
}

TEST_CASE("get_slay_multiplier returns nullopt without a slay for the kind")
{
    TrFlags flags;
    flags.set(TR_SLAY_DRAGON);
    flags.set(TR_BRAND_FIRE);
    CHECK_UNARY_FALSE(get_slay_multiplier(flags, MonsterKindType::ORC, SlayingAttackType::MELEE).has_value());
    CHECK_UNARY_FALSE(get_slay_multiplier(TrFlags{}, MonsterKindType::DRAGON, SlayingAttackType::MELEE).has_value());
}

TEST_CASE("brand multipliers depend on the attack type and the weakness")
{
    CHECK_EQ(get_brand_multiplier(SlayingAttackType::MELEE), MULTIPLY{ 25 });
    CHECK_EQ(get_brand_multiplier(SlayingAttackType::SHOT), MULTIPLY{ 17 });
    CHECK_EQ(get_hurt_brand_multiplier(SlayingAttackType::MELEE), MULTIPLY{ 50 });
    CHECK_EQ(get_hurt_brand_multiplier(SlayingAttackType::SHOT), MULTIPLY{ 25 });
}
