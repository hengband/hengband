/*!
 * @file dancer-data-type.h
 * @date 2026/12/11
 * @author Habu
 * @brief 踊り子の職業固有データ
 */

#pragma once

#include "util/point-2d.h"
#include <cstdint>

/*!
 * @brief 踊り子が維持する舞の種類
 */
enum class DancerDanceType : uint8_t {
    NONE = 0,
    LURE = 1, //!< 誘いの舞
    BEWILDER = 2, //!< 惑わしの舞
    DISCERN = 3, //!< 見切りの舞
    INSPIRE = 4, //!< 鼓舞の舞
    DAZZLE = 5, //!< 幻惑の舞
    BLADE = 6, //!< 剣の舞
};

struct dancer_data_type {
    int beat{}; //!< 拍 (0〜MAX_BEAT)
    DancerDanceType dance{}; //!< 維持している舞
    Pos2DVec last_move{ 0, 0 }; //!< 直前の移動の向き (動いていなければ 0, 0)
    Pos2D prev_pos{ 0, 0 }; //!< 直前の移動で離れたマス (残像の位置)
    bool moved_this_turn{}; //!< この行動で移動したか (行動の終わりに参照して消す。セーブしない)
    bool switched_dance_this_turn{}; //!< この行動で舞を切り替えたか (動かなくても拍を減らさない。行動の終わりに消す。セーブしない)
    int audience{}; //!< 観客 (自分を見ている敵対モンスター) の数 (毎ターン数え直すのでセーブしない)
    bool is_evading{}; //!< 範囲攻撃を見切っている最中か (被弾で拍を減らさない。セーブしない)
    int breathless{}; //!< 息切れで拍が溜まらない残りの行動の数

    /*!
     * @brief 直前の行動が移動で、残像が出ているかを返す
     * @return 残像が出ているなら true
     */
    bool has_afterimage() const
    {
        return this->last_move != Pos2DVec{ 0, 0 };
    }
};
