/*!
 * @file player-diet.h
 * @date 2026/12/20
 * @brief プレイヤーの食事の種類と、食べ物による栄養の取り方
 * @details 種族と、憑依術師の場合は憑依先の身体から、食事の種類が決まる。
 */

#pragma once

#include "system/angband.h"

class ItemEntity;
class PlayerType;

enum class PlayerDietType {
    NORMAL, //!< 通常の食事
    SKELETON, //!< 骸骨 (食べ物がアゴを素通りする)
    BLOOD, //!< 血だけで満たされる (食べ物はわずかな栄養にしかならない)
    ANIMAL, //!< 動物の食物を栄養にできない
    MORTAL_POOR, //!< 生者の食物を、ほとんど栄養にできない
};

class PlayerDiet {
public:
    explicit PlayerDiet(PlayerType *player_ptr);

    PlayerDietType get_type() const;
    void digest(const ItemEntity &item, INVENTORY_IDX i_idx) const;

private:
    PlayerType *player_ptr;

    bool burn_corpse(const ItemEntity &item, INVENTORY_IDX i_idx) const;
    void digest_as_skeleton(const ItemEntity &item) const;
    void digest_as_vampire(const ItemEntity &item) const;
    void digest_as_animal_poor(const ItemEntity &item) const;
    void digest_as_mortal_poor(const ItemEntity &item) const;
    void digest_normally(const ItemEntity &item) const;
};
