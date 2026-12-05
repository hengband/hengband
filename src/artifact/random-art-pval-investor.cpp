/*!
 * @file random-art-pval-investor.cpp
 * @brief ランダムアーティファクトにpvalを追加する処理
 * @date 2020/07/14
 * @author Hourier
 */

#include "artifact/random-art-pval-investor.h"
#include "artifact/random-art-bias-types.h"
#include "object-enchant/tr-types.h"
#include "object-hook/hook-weapon.h"
#include "object/tval-types.h"
#include "sv-definition/sv-armor-types.h"
#include "system/item/item-entity.h"
#include "util/bit-flags-calculator.h"

static bool random_art_bias_magic_mastery(ItemEntity *o_ptr)
{
    return (o_ptr->bi_key.tval() == ItemKindType::GLOVES) && o_ptr->add_random_artifact_flag(TR_MAGIC_MASTERY);
}

static bool switch_random_art_bias(ItemEntity *o_ptr)
{
    switch (o_ptr->artifact_bias) {
    case RandomArtifactBias::WARRIOR:
        return o_ptr->add_random_artifact_flag(TR_STR) || o_ptr->add_random_artifact_flag(TR_CON) || o_ptr->add_random_artifact_flag(TR_DEX);
    case RandomArtifactBias::MAGE:
        return o_ptr->add_random_artifact_flag(TR_INT) || random_art_bias_magic_mastery(o_ptr);
    case RandomArtifactBias::RANGER:
        return o_ptr->add_random_artifact_flag(TR_DEX) || o_ptr->add_random_artifact_flag(TR_CON) || o_ptr->add_random_artifact_flag(TR_STR);
    case RandomArtifactBias::ROGUE:
        return o_ptr->add_random_artifact_flag(TR_STEALTH) || o_ptr->add_random_artifact_flag(TR_SEARCH);
    case RandomArtifactBias::STR:
        return o_ptr->add_random_artifact_flag(TR_STR);
    case RandomArtifactBias::INT:
        return o_ptr->add_random_artifact_flag(TR_INT);
    case RandomArtifactBias::PRIESTLY:
    case RandomArtifactBias::WIS:
        return o_ptr->add_random_artifact_flag(TR_WIS);
    case RandomArtifactBias::DEX:
        return o_ptr->add_random_artifact_flag(TR_DEX);
    case RandomArtifactBias::CON:
        return o_ptr->add_random_artifact_flag(TR_CON);
    case RandomArtifactBias::CHR:
        return o_ptr->add_random_artifact_flag(TR_CHR);
    default:
        return false;
    }
}

static bool random_art_bias_decrease_mana(ItemEntity *o_ptr)
{
    auto should_skip = (o_ptr->artifact_bias != RandomArtifactBias::MAGE) && (o_ptr->artifact_bias != RandomArtifactBias::PRIESTLY);
    should_skip |= o_ptr->bi_key != BaseitemKey(ItemKindType::SOFT_ARMOR, SV_ROBE);
    should_skip |= o_ptr->art_flags.has(TR_DEC_MANA);
    if (should_skip || !one_in_(3)) {
        return false;
    }

    return o_ptr->add_random_artifact_flag(TR_DEC_MANA);
}

/*!
 * @brief ランダムアーティファクト生成中、対象のオブジェクトにpval能力を付加する。/ Add one pval on generation of randam artifact.
 * @details 優先的に付加されるpvalがランダムアーティファクトバイアスに依存して存在する。
 * 原則的候補は腕力、知力、賢さ、器用さ、耐久、魅力、探索、隠密、赤外線視力、加速。武器のみ採掘、追加攻撃も候補に入る。
 * @attention オブジェクトのtval、svalに依存したハードコーディング処理がある。
 * @param o_ptr 対象のオブジェクト構造体ポインタ
 */
void random_plus(ItemEntity *o_ptr)
{
    if (switch_random_art_bias(o_ptr) || random_art_bias_decrease_mana(o_ptr)) {
        return;
    }

    const auto this_type = o_ptr->is_weapon_ammo() ? 23 : 19;
    switch (randint1(this_type)) {
    case 1:
    case 2:
        o_ptr->art_flags.set(TR_STR);
        if (!o_ptr->has_bias() && !one_in_(13)) {
            o_ptr->artifact_bias = RandomArtifactBias::STR;
        } else if (!o_ptr->has_bias() && one_in_(7)) {
            o_ptr->artifact_bias = RandomArtifactBias::WARRIOR;
        }

        break;
    case 3:
    case 4:
        o_ptr->art_flags.set(TR_INT);
        if (!o_ptr->has_bias() && !one_in_(13)) {
            o_ptr->artifact_bias = RandomArtifactBias::INT;
        } else if (!o_ptr->has_bias() && one_in_(7)) {
            o_ptr->artifact_bias = RandomArtifactBias::MAGE;
        }

        break;
    case 5:
    case 6:
        o_ptr->art_flags.set(TR_WIS);
        if (!o_ptr->has_bias() && !one_in_(13)) {
            o_ptr->artifact_bias = RandomArtifactBias::WIS;
        } else if (!o_ptr->has_bias() && one_in_(7)) {
            o_ptr->artifact_bias = RandomArtifactBias::PRIESTLY;
        }

        break;
    case 7:
    case 8:
        o_ptr->art_flags.set(TR_DEX);
        if (!o_ptr->has_bias() && !one_in_(13)) {
            o_ptr->artifact_bias = RandomArtifactBias::DEX;
        } else if (!o_ptr->has_bias() && one_in_(7)) {
            o_ptr->artifact_bias = RandomArtifactBias::ROGUE;
        }

        break;
    case 9:
    case 10:
        o_ptr->art_flags.set(TR_CON);
        if (!o_ptr->has_bias() && !one_in_(13)) {
            o_ptr->artifact_bias = RandomArtifactBias::CON;
        } else if (!o_ptr->has_bias() && one_in_(9)) {
            o_ptr->artifact_bias = RandomArtifactBias::RANGER;
        }

        break;
    case 11:
    case 12:
        o_ptr->art_flags.set(TR_CHR);
        if (!o_ptr->has_bias() && !one_in_(13)) {
            o_ptr->artifact_bias = RandomArtifactBias::CHR;
        }

        break;
    case 13:
    case 14:
        o_ptr->art_flags.set(TR_STEALTH);
        if (!o_ptr->has_bias() && one_in_(3)) {
            o_ptr->artifact_bias = RandomArtifactBias::ROGUE;
        }

        break;
    case 15:
    case 16:
        o_ptr->art_flags.set(TR_SEARCH);
        if (!o_ptr->has_bias() && one_in_(9)) {
            o_ptr->artifact_bias = RandomArtifactBias::RANGER;
        }

        break;
    case 17:
    case 18:
        o_ptr->art_flags.set(TR_INFRA);
        break;
    case 19:
        o_ptr->art_flags.set(TR_SPEED);
        if (!o_ptr->has_bias() && one_in_(11)) {
            o_ptr->artifact_bias = RandomArtifactBias::ROGUE;
        }

        break;
    case 20:
    case 21:
        o_ptr->art_flags.set(TR_TUNNEL);
        break;
    case 22:
    case 23:
        if (o_ptr->bi_key.tval() == ItemKindType::BOW) {
            random_plus(o_ptr);
            break;
        }

        o_ptr->art_flags.set(TR_BLOWS);
        if (!o_ptr->has_bias() && one_in_(11)) {
            o_ptr->artifact_bias = RandomArtifactBias::WARRIOR;
        }

        break;
    }
}
