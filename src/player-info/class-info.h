/*!
 * @file class-info.h
 * @brief プレイヤーの職業に関する諸テーブルの定義
 */

#pragma once

#include "locale/localized-string.h"
#include "object/tval-types.h"
#include "player-info/class-types.h"
#include "realm/realm-types.h"
#include "spell/magic-type.h"
#include "system/angband.h"
#include "util/enum-converter.h"
#include <array>
#include <map>
#include <string>
#include <tl/optional.hpp>
#include <vector>

/** 1 つの領域の魔法書の巻数 (習得できる巻数を省略したときの値) */
constexpr auto MAX_BOOKS_IN_REALM = 4;

/*
 * Information about the player's "magic"
 *
 * Note that a player with a "spell_book" of "zero" is illiterate.
 */

struct player_magic {
    ItemKindType spell_book{}; /* Tval of spell books (if any) */
    bool has_glove_mp_penalty{}; /* 籠手装備によるMP減少 */
    bool has_magic_fail_rate_cap{}; /* 魔法失率の5%キャップ */
    bool is_spell_trainable{}; /* 魔法熟練度 */

    int spell_stat{}; /* Stat for spells (if any)  */

    tl::optional<int> spell_first; /* 最初の魔法を使えるレベル (魔法を使わない職業は値なし) */
    int spell_weight{}; /* Weight that hurts spells */

    magic_type info[enum2i(RealmType::MAX)][32]{}; /* The available spells (第一領域として選んだときの値。技能領域の行も持つ) */
    magic_type info_second[enum2i(RealmType::MAX)][32]{}; /* 第二領域として選んだときの値 */

    /* 領域ごとの習得できる巻数 (1〜4。この巻より後ろの魔法書は使えない) */
    std::array<int, enum2i(RealmType::MAX)> max_book = make_default_max_book();

    /* 領域ごとの得意さの段階 (正が得意、負が不得意)。職業が選べない魔法領域と技能領域は値なし */
    std::array<tl::optional<int>, enum2i(RealmType::MAX)> aptitude{}; /* 第一領域として選んだときの段階 */
    std::array<tl::optional<int>, enum2i(RealmType::MAX)> aptitude_second{}; /* 第二領域として選んだときの段階 */

    const magic_type &spell_info(RealmType realm, int spell_id, RealmPosition position) const;
    tl::optional<int> realm_aptitude(RealmType realm, RealmPosition position) const;
    bool has_distinct_second(RealmType realm) const;
    void set_technic_base_values();

private:
    static constexpr std::array<int, enum2i(RealmType::MAX)> make_default_max_book()
    {
        std::array<int, enum2i(RealmType::MAX)> books{};
        books.fill(MAX_BOOKS_IN_REALM);
        return books;
    }
};

extern std::vector<player_magic> class_magics_info;
extern const player_magic *mp_ptr;

struct player_class_info {
    LocalizedString title; /* Type of class */

    int16_t c_adj[6]; /* Class stat modifier */

    int16_t c_dis; /* class disarming */
    int16_t c_dev; /* class magic devices */
    int16_t c_sav; /* class saving throws */
    int16_t c_stl; /* class stealth */
    int16_t c_srh; /* class searching ability */
    int16_t c_fos; /* class searching frequency */
    int16_t c_thn; /* class to hit (normal) */
    int16_t c_thb; /* class to hit (bows) */

    int16_t x_dis; /* extra disarming */
    int16_t x_dev; /* extra magic devices */
    int16_t x_sav; /* extra saving throws */
    int16_t x_stl; /* extra stealth */
    int16_t x_srh; /* extra searching ability */
    int16_t x_fos; /* extra searching frequency */
    int16_t x_thn; /* extra to hit (normal) */
    int16_t x_thb; /* extra to hit (bows) */

    int16_t c_mhp; /* Class hit-dice adjustment */
    int16_t c_exp; /* Class experience factor */

    byte pet_upkeep_div; /* Pet upkeep divider */

    int num;
    int wgt;
    int mul;
};

enum class PlayerClassType : short;
extern const player_class_info *cp_ptr;
extern const std::map<PlayerClassType, player_class_info> class_info;
extern const std::map<PlayerClassType, std::vector<std::string>> player_titles;
