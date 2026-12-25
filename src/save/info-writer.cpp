/*!
 * @file info-writer.cpp
 * @brief セーブデータへ店舗やオプションなどの情報を書き込む
 */

#include "save/info-writer.h"
#include "birth/quick-start.h"
#include "game-option/cheat-options.h"
#include "game-option/option-flags.h"
#include "game-option/option-types-table.h"
#include "game-option/special-options.h"
#include "player-ability/player-ability-types.h"
#include "save/item-writer.h"
#include "save/save-util.h"
#include "save/save.h"
#include "store/store-util.h"
#include "system/angband-system.h"
#include "system/angband.h"
#include "system/inner-game-data.h"
#include "system/item/item-entity.h"
#include "system/player/player-level.h"
#include "util/enum-converter.h"
#include "world/world.h"
#include <ranges>

/*!
 * @brief セーブデータに店舗情報を書き込む
 * @param store_ptr 店舗情報の参照
 */
void wr_store(const Store &store)
{
    wr_u32b(store.store_open);
    wr_s16b(store.insult_cur);
    wr_byte(store.owner);
    wr_s16b(store.stock_num);
    wr_s16b(store.good_buy);
    wr_s16b(store.bad_buy);
    wr_s32b(store.last_visit);
    for (int j = 0; j < store.stock_num; j++) {
        wr_item(*store.stock[j]);
    }
}

/*!
 * @brief セーブデータに乱数情報を書き込む / Write RNG state
 * @param なし
 */
void wr_randomizer(void)
{
    wr_u16b(0);
    wr_u16b(0);
    std::array<uint32_t, xso::rng32::word_count()> state;
    AngbandSystem::get_instance().get_rng().get_state(state.begin());
    for (const auto s : state) {
        wr_u32b(s);
    }
    for (int i = state.size(); i < RAND_DEG; i++) {
        wr_u32b(0);
    }
}

/*!
 * @brief ゲームオプション情報を書き込む / Write the "options"
 */
void wr_options()
{
    for (int i = 0; i < 4; i++) {
        wr_u32b(0L);
    }

    wr_u32b(delay_factor);

    wr_byte(hitpoint_warn);
    wr_byte(mana_warn);

    /*** Cheating options ***/
    uint16_t c = 0;
    if (AngbandWorld::get_instance().wizard) {
        c |= 0x0002;
    }

    if (cheat_sight) {
        c |= 0x0040;
    }

    if (cheat_turn) {
        c |= 0x0080;
    }

    if (cheat_peek) {
        c |= 0x0100;
    }

    if (cheat_hear) {
        c |= 0x0200;
    }

    if (cheat_room) {
        c |= 0x0400;
    }

    if (cheat_xtra) {
        c |= 0x0800;
    }

    if (cheat_know) {
        c |= 0x1000;
    }

    if (cheat_live) {
        c |= 0x2000;
    }

    if (cheat_save) {
        c |= 0x4000;
    }

    if (cheat_diary_output) {
        c |= 0x8000;
    }

    if (cheat_immortal) {
        c |= 0x0020;
    }

    wr_u16b(c);

    wr_bool(autosave_l);
    wr_bool(autosave_t);
    wr_s16b(autosave_freq);

    for (auto &option : option_info) {
        int os = option.flag_position;
        int ob = option.offset;
        if (*option.value) {
            g_option_flags[os] |= (1UL << ob);
        } else {
            g_option_flags[os] &= ~(1UL << ob);
        }
    }

    for (const auto &option_flag : g_option_flags) {
        wr_u32b(option_flag);
    }

    for (const auto &option_mask : g_option_masks) {
        wr_u32b(option_mask);
    }

    for (const auto &window_flag : g_window_flags) {
        wr_FlagGroup_bytes(window_flag, wr_byte, 4);
    }

    for (const auto &window_mask : g_window_masks) {
        wr_FlagGroup_bytes(window_mask, wr_byte, 4);
    }
}

/*!
 * @brief ダミー情報スキップを書き込む / Hack -- Write the "ghost" info
 */
void wr_ghost(void)
{
    wr_string(_("不正なゴースト", "Broken Ghost"));
    for (int i = 0; i < 60; i++) {
        wr_byte(0);
    }
}

/*!
 * @brief クイック・スタート情報を書き込む / Save quick start data
 */
void save_quick_start(void)
{
    wr_byte(previous_char.psex);
    wr_byte((byte)previous_char.prace);
    wr_byte((byte)previous_char.pclass);
    wr_byte((byte)previous_char.ppersonality);
    wr_byte((byte)previous_char.realm1);
    wr_byte((byte)previous_char.realm2);

    wr_s16b(previous_char.age);
    wr_s16b(previous_char.ht);
    wr_s16b(previous_char.wt);
    wr_s16b(previous_char.sc);
    wr_s32b(previous_char.au);

    for (int i = 0; i < A_MAX; i++) {
        wr_s16b(previous_char.stat_max[i]);
    }

    for (int i = 0; i < A_MAX; i++) {
        wr_s16b(previous_char.stat_max_max[i]);
    }

    for (const auto i : std::views::iota(0, PLAYER_MAX_MAX_LEVEL)) {
        wr_s16b((int16_t)previous_char.player_hp[i]);
    }

    wr_s16b(previous_char.chaos_patron);
    for (int i = 0; i < 8; i++) {
        wr_s16b(enum2i(previous_char.vir_types[i]));
    }

    for (const auto &line : previous_char.history) {
        wr_string(line);
    }

    /* UNUSED : Was number of random quests */
    wr_byte(0);
    if (InnerGameData::get_instance().is_no_score()) {
        previous_char.quick_ok = false;
    }

    wr_byte((byte)previous_char.quick_ok);
}
