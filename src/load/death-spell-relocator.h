/*!
 * @file death-spell-relocator.h
 * @brief 古いセーブデータの暗黒領域の呪文番号を、今の並びへ読み替えるクラスの定義
 */

#pragma once

#include <cstdint>
#include <tl/optional.hpp>

class PlayerType;

//! セーブデータのバージョン 35 までの暗黒領域の呪文番号を、今の並びへ読み替える
class DeathSpellRelocator {
public:
    DeathSpellRelocator() = delete;

    static tl::optional<int> relocate(int old_spell_id);
    static uint32_t relocate_flags(uint32_t old_flags);
    static int count_removed(uint32_t old_flags);
    static void relocate_player(PlayerType *player_ptr);
};
