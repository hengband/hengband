/*!
 * @file chest.cpp
 * @brief 箱を開けたときの中身と罠の処理
 */

#include "specific-object/chest.h"
#include "effect/attribute-types.h"
#include "floor/floor-object.h"
#include "grid/grid.h"
#include "grid/trap.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "monster-floor/monster-summon.h"
#include "monster-floor/place-monster-types.h"
#include "object-enchant/item-apply-magic.h"
#include "object/object-info.h"
#include "player-info/class-info.h"
#include "player/player-damage.h"
#include "spell-kind/spells-equipment.h"
#include "spell-kind/spells-launcher.h"
#include "spell-kind/spells-sight.h"
#include "spell/spells-summon.h"
#include "spell/summon-types.h"
#include "status/bad-status-setter.h"
#include "status/base-status.h"
#include "status/poison-resistance-checker.h"
#include "sv-definition/sv-other-types.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "view/display-messages.h"

/*! この値以降の小項目IDを持った箱は大型の箱としてドロップ数を増やす / Special "sval" limit -- first "large" chest */
constexpr auto SV_CHEST_MIN_LARGE = 4;

Chest::Chest(PlayerType *player_ptr)
    : player_ptr(player_ptr)
{
}

/*!
 * @brief 箱からアイテムを引き出す
 * @param scatter TRUEならばトラップによるアイテムの拡散処理
 * @param pos 箱の座標
 * @param chest 箱のアイテム
 */
void Chest::open(bool scatter, const Pos2D &pos, std::shared_ptr<ItemEntity> chest)
{
    BIT_FLAGS mode = AM_GOOD | AM_FORBID_CHEST;
    auto &floor = *this->player_ptr->current_floor_ptr;
    if (!find_item_index(floor.o_list, chest)) {
        msg_print(_("箱は既に壊れてしまっている…", "The chest was broken and you couldn't open it..."));
        return;
    }

    auto &item = *chest;

    /* Small chests often hold "gold" */
    const auto sval = *item.bi_key.sval();
    auto small = sval < SV_CHEST_MIN_LARGE;

    /* Determine how much to drop (see above) */
    auto number = (sval % SV_CHEST_MIN_LARGE) * 2;

    if (sval == SV_CHEST_KANDUME) {
        number = 5;
        small = false;
        mode |= AM_GREAT;
        floor.object_level = item.chest_level;
    } else {
        floor.object_level = std::abs(item.pval) + 10;
    }

    if (item.pval == 0) {
        number = 0;
    }

    for (; number > 0; --number) {
        ItemEntity item_inner_chest;
        if (small && one_in_(4)) {
            item_inner_chest = floor.make_gold();
        } else {
            auto item_inner_chest_opt = make_object(this->player_ptr, mode);
            if (!item_inner_chest_opt) {
                continue;
            }
            item_inner_chest = std::move(*item_inner_chest_opt);
        }

        if (!scatter) {
            /* Normally, drop object near the chest. */
            (void)drop_near(this->player_ptr, item_inner_chest, pos);
            continue;
        }

        /* If chest scatters its contents, pick any floor square. */
        for (auto i = 0; i < 200; i++) {
            const auto y = randint0(MAX_HGT);
            const auto x = randint0(MAX_WID);
            const Pos2D pos_random(y, x); //!< @details 乱数引数の標準を固定する.
            if (!floor.is_empty_at(pos_random) || (pos_random == this->player_ptr->get_position())) {
                continue;
            }

            (void)drop_near(this->player_ptr, item_inner_chest, pos_random);
            break;
        }
    }

    floor.object_level = floor.base_level;
    item.pval = 0;
    item.mark_as_known();
    DeferredUpdateRequests::get_instance().request_floor_item_lists_redrawing();
}

/*!
 * @brief 箱のトラップ処理
 * @param pos 箱の座標
 * @param chest 箱のアイテム
 * @details 罠の効果で箱自身が壊れて削除されることがあるため、箱は番号ではなくshared_ptrで保持する。
 */
void Chest::fire_trap(const Pos2D &pos, std::shared_ptr<ItemEntity> chest)
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    const auto exists = [&floor, &chest] { return find_item_index(floor.o_list, chest).has_value(); };
    auto *o_ptr = chest.get();

    int mon_level = o_ptr->chest_level;

    /* Ignore disarmed chests */
    if (o_ptr->pval <= 0) {
        return;
    }

    const auto &trap = chest_traps[o_ptr->pval];

    /* Lose strength */
    if (trap.has(ChestTrapType::LOSE_STR)) {
        msg_print(_("仕掛けられていた小さな針に刺されてしまった！", "A small needle has pricked you!"));
        take_hit(this->player_ptr, DAMAGE_NOESCAPE, Dice::roll(1, 4), _("毒針", "a poison needle"));
        (void)do_dec_stat(this->player_ptr, A_STR);
    }

    /* Lose constitution */
    if (trap.has(ChestTrapType::LOSE_CON)) {
        msg_print(_("仕掛けられていた小さな針に刺されてしまった！", "A small needle has pricked you!"));
        take_hit(this->player_ptr, DAMAGE_NOESCAPE, Dice::roll(1, 4), _("毒針", "a poison needle"));
        (void)do_dec_stat(this->player_ptr, A_CON);
    }

    /* Poison */
    if (trap.has(ChestTrapType::POISON)) {
        msg_print(_("突如吹き出した緑色のガスに包み込まれた！", "A puff of green gas surrounds you!"));
        if (!PoisonResistanceChecker::has_resistance(this->player_ptr)) {
            (void)BadStatusSetter(this->player_ptr).mod_poison(10 + randint1(20));
        }
    }

    /* Paralyze */
    if (trap.has(ChestTrapType::PARALYZE)) {
        msg_print(_("突如吹き出した黄色いガスに包み込まれた！", "A puff of yellow gas surrounds you!"));
        if (!this->player_ptr->free_act) {
            (void)BadStatusSetter(this->player_ptr).mod_paralysis(10 + randint1(20));
        }
    }

    /* Summon monsters */
    if (trap.has(ChestTrapType::SUMMON)) {
        int num = 2 + randint1(3);
        msg_print(_("突如吹き出した煙に包み込まれた！", "You are enveloped in a cloud of smoke!"));
        for (auto i = 0; i < num; i++) {
            if (randint1(100) < this->player_ptr->current_floor_ptr->dun_level) {
                activate_hi_summon(this->player_ptr, this->player_ptr->y, this->player_ptr->x, false);
            } else {
                (void)summon_specific(this->player_ptr, pos.y, pos.x, mon_level, SUMMON_NONE, (PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_PET));
            }
        }
    }

    /* Elemental summon. */
    if (trap.has(ChestTrapType::E_SUMMON)) {
        msg_print(_("宝を守るためにエレメンタルが現れた！", "Elemental beings appear to protect their treasures!"));
        for (auto i = 0; i < randint1(3) + 5; i++) {
            (void)summon_specific(this->player_ptr, pos.y, pos.x, mon_level, SUMMON_ELEMENTAL, (PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_PET));
        }
    }

    /* Force clouds, then summon birds. */
    if (trap.has(ChestTrapType::BIRD_STORM)) {
        msg_print(_("鳥の群れがあなたを取り巻いた！", "A storm of birds swirls around you!"));

        for (auto i = 0; i < randint1(3) + 3; i++) {
            (void)fire_meteor(this->player_ptr, -1, AttributeType::FORCE, pos.y, pos.x, o_ptr->pval / 5, 7);
        }

        for (auto i = 0; i < randint1(5) + o_ptr->pval / 5; i++) {
            (void)summon_specific(this->player_ptr, pos.y, pos.x, mon_level, SUMMON_BIRD, (PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_PET));
        }
    }

    /* Various colorful summonings. */
    if (trap.has(ChestTrapType::H_SUMMON)) {
        /* Summon demons. */
        if (one_in_(4)) {
            msg_print(_("炎と硫黄の雲の中に悪魔が姿を現した！", "Demons materialize in clouds of fire and brimstone!"));
            for (auto i = 0; i < randint1(3) + 2; i++) {
                (void)fire_meteor(this->player_ptr, -1, AttributeType::FIRE, pos.y, pos.x, 10, 5);
                (void)summon_specific(this->player_ptr, pos.y, pos.x, mon_level, SUMMON_DEMON, (PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_PET));
            }
        }

        /* Summon dragons. */
        else if (one_in_(3)) {
            msg_print(_("暗闇にドラゴンの影がぼんやりと現れた！", "Draconic forms loom out of the darkness!"));
            for (auto i = 0; i < randint1(3) + 2; i++) {
                (void)summon_specific(this->player_ptr, pos.y, pos.x, mon_level, SUMMON_DRAGON, (PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_PET));
            }
        }

        /* Summon hybrids. */
        else if (one_in_(2)) {
            msg_print(_("奇妙な姿の怪物が襲って来た！", "Creatures strange and twisted assault you!"));
            for (auto i = 0; i < randint1(5) + 3; i++) {
                (void)summon_specific(this->player_ptr, pos.y, pos.x, mon_level, SUMMON_HYBRID, (PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_PET));
            }
        }

        /* Summon vortices (scattered) */
        else {
            msg_print(_("渦巻が合体し、破裂した！", "Vortices coalesce and wreak destruction!"));
            for (auto i = 0; i < randint1(3) + 2; i++) {
                (void)summon_specific(this->player_ptr, pos.y, pos.x, mon_level, SUMMON_VORTEX, (PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_NO_PET));
            }
        }
    }

    /* Dispel player. */
    if ((trap.has(ChestTrapType::RUNES_OF_EVIL)) && exists()) {
        msg_print(_("恐ろしい声が響いた:  「暗闇が汝をつつまん！」", "Hideous voices bid:  'Let the darkness have thee!'"));
        for (auto count = 4 + randint0(3); count > 0; count--) {
            if (randint1(100 + o_ptr->pval * 2) <= this->player_ptr->skill_sav) {
                continue;
            }

            if (one_in_(6)) {
                take_hit(this->player_ptr, DAMAGE_NOESCAPE, Dice::roll(5, 20), _("破滅のトラップの宝箱", "a chest dispel-player trap"));
                continue;
            }

            BadStatusSetter bss(this->player_ptr);
            if (one_in_(5)) {
                (void)bss.mod_cut(200);
                continue;
            }

            if (one_in_(4)) {
                if (!this->player_ptr->free_act) {
                    (void)bss.mod_paralysis(2 + randint0(6));
                } else {
                    (void)bss.mod_stun(10 + randint0(100));
                }

                continue;
            }

            if (one_in_(3)) {
                apply_disenchant(this->player_ptr, 0);
                continue;
            }

            if (one_in_(2)) {
                (void)do_dec_stat(this->player_ptr, A_STR);
                (void)do_dec_stat(this->player_ptr, A_DEX);
                (void)do_dec_stat(this->player_ptr, A_CON);
                (void)do_dec_stat(this->player_ptr, A_INT);
                (void)do_dec_stat(this->player_ptr, A_WIS);
                (void)do_dec_stat(this->player_ptr, A_CHR);
                continue;
            }

            (void)fire_meteor(this->player_ptr, -1, AttributeType::NETHER, pos.y, pos.x, 150, 1);
        }
    }

    /* Aggravate monsters. */
    if (trap.has(ChestTrapType::ALARM)) {
        msg_print(_("けたたましい音が鳴り響いた！", "An alarm sounds!"));
        aggravate_monsters(this->player_ptr, 0);
    }

    /* Explode */
    if ((trap.has(ChestTrapType::EXPLODE)) && exists()) {
        msg_print(_("突然、箱が爆発した！", "There is a sudden explosion!"));
        msg_print(_("箱の中の物はすべて粉々に砕け散った！", "Everything inside the chest is destroyed!"));
        o_ptr->pval = 0;
        DeferredUpdateRequests::get_instance().request_floor_item_lists_redrawing();
        sound(SoundKind::EXPLODE);
        take_hit(this->player_ptr, DAMAGE_ATTACK, Dice::roll(5, 8), _("爆発する箱", "an exploding chest"));
    }
    /* Scatter contents. */
    if ((trap.has(ChestTrapType::SCATTER)) && exists()) {
        msg_print(_("宝箱の中身はダンジョンじゅうに散乱した！", "The contents of the chest scatter all over the dungeon!"));
        this->open(true, pos, chest);
    }
}
