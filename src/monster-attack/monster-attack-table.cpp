#include "monster-attack/monster-attack-table.h"
#include "effect/attribute-types.h"
#include "monster-attack/monster-attack-effect.h"

/*!
 * @brief モンスターの打撃効力テーブル /
 * The table of monsters' blow effects
 */
const mbe_info_type mbe_info[static_cast<int>(RaceBlowEffectType::MAX)] = {
    {
        0,
        AttributeType::NONE,
    }, /* None      */

    {
        60,
        AttributeType::MONSTER_MELEE,
    }, /* HURT      */

    {
        5,
        AttributeType::POIS,
    }, /* POISON    */

    {
        20,
        AttributeType::DISENCHANT,
    }, /* UN_BONUS  */

    {
        15,
        AttributeType::MONSTER_MELEE,
    },
    /* UN_POWER  */ /* ToDo: Apply the correct effects */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EAT_GOLD  */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EAT_ITEM  */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EAT_FOOD  */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EAT_LITE  */

    {
        0,
        AttributeType::ACID,
    }, /* ACID      */

    {
        10,
        AttributeType::ELEC,
    }, /* ELEC      */

    {
        10,
        AttributeType::FIRE,
    }, /* FIRE      */

    {
        10,
        AttributeType::COLD,
    }, /* COLD      */

    {
        2,
        AttributeType::MONSTER_MELEE,
    }, /* BLIND     */

    {
        10,
        AttributeType::CONFUSION,
    }, /* CONFUSE   */

    {
        10,
        AttributeType::MONSTER_MELEE,
    }, /* TERRIFY   */

    {
        2,
        AttributeType::MONSTER_MELEE,
    }, /* PARALYZE  */

    {
        0,
        AttributeType::MONSTER_MELEE,
    }, /* LOSE_STR  */

    {
        0,
        AttributeType::MONSTER_MELEE,
    }, /* LOSE_INT  */

    {
        0,
        AttributeType::MONSTER_MELEE,
    }, /* LOSE_WIS  */

    {
        0,
        AttributeType::MONSTER_MELEE,
    }, /* LOSE_DEX  */

    {
        0,
        AttributeType::MONSTER_MELEE,
    }, /* LOSE_CON  */

    {
        0,
        AttributeType::MONSTER_MELEE,
    }, /* LOSE_CHR  */

    {
        2,
        AttributeType::MONSTER_MELEE,
    }, /* LOSE_ALL  */

    {
        60,
        AttributeType::ROCKET,
    }, /* SHATTER   */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EXP_10    */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EXP_20    */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EXP_40    */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EXP_80    */

    {
        5,
        AttributeType::POIS,
    }, /* DISEASE   */

    {
        5,
        AttributeType::TIME,
    }, /* TIME      */

    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* EXP_VAMP  */

    {
        5,
        AttributeType::MANA,
    }, /* DR_MANA   */

    {
        60,
        AttributeType::MONSTER_MELEE,
    }, /* SUPERHURT */
    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* INERTIA */
    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* STUN */
    {
        5,
        AttributeType::MONSTER_MELEE,
    }, /* HUNGRY */
    {
        0,
        AttributeType::NONE,
    }, /* FLAVOR */
};

/*!
 * @brief 打撃方法の性質を返す
 * @param method 打撃方法
 * @return 打撃方法の性質 (NONE と MAX はすべて持たない)
 */
RaceBlowMethodTraits get_blow_method_traits(RaceBlowMethodType method)
{
    switch (method) {
    case RaceBlowMethodType::HIT:
        return { .touches = true, .can_be_evaded = true, .cuts = true, .stuns = true };
    case RaceBlowMethodType::CLAW:
    case RaceBlowMethodType::BITE:
    case RaceBlowMethodType::SLASH:
        return { .touches = true, .can_be_evaded = true, .cuts = true, .stuns = false };
    case RaceBlowMethodType::PUNCH:
    case RaceBlowMethodType::KICK:
    case RaceBlowMethodType::BUTT:
    case RaceBlowMethodType::CRUSH:
        return { .touches = true, .can_be_evaded = true, .cuts = false, .stuns = true };
    case RaceBlowMethodType::TOUCH:
    case RaceBlowMethodType::STING:
    case RaceBlowMethodType::ENGULF:
    case RaceBlowMethodType::CHARGE:
        return { .touches = true, .can_be_evaded = true, .cuts = false, .stuns = false };
    case RaceBlowMethodType::CRAWL:
        return { .touches = true, .can_be_evaded = false, .cuts = false, .stuns = false };
    case RaceBlowMethodType::DROOL:
    case RaceBlowMethodType::SPIT:
    case RaceBlowMethodType::EXPLODE:
    case RaceBlowMethodType::GAZE:
    case RaceBlowMethodType::WAIL:
    case RaceBlowMethodType::SPORE:
    case RaceBlowMethodType::XXX4:
    case RaceBlowMethodType::BEG:
    case RaceBlowMethodType::INSULT:
    case RaceBlowMethodType::MOAN:
    case RaceBlowMethodType::SHOW:
    case RaceBlowMethodType::NONE:
    case RaceBlowMethodType::MAX:
        return {};
    }

    return {};
}
