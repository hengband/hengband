/*!
 * @brief セーブファイル読み込み処理 / Purpose: support for loading savefiles -BEN-
 * @date 2014/07/07
 * @author
 * Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke
 *
 * This software may be copied and distributed for educational, research,
 * and not for profit purposes provided that this copyright and statement
 * are included in all such copies.  Other copyrights may also apply.
 */

#include "load/load.h"
#include "core/asking-player.h"
#include "game-option/birth-options.h"
#include "inventory/inventory-slot-types.h"
#include "io/files-util.h"
#include "io/report.h"
#include "io/uid-checker.h"
#include "load/angband-version-comparer.h"
#include "load/artifact-record-loader.h"
#include "load/dummy-loader.h"
#include "load/dungeon-loader.h"
#include "load/extra-loader.h"
#include "load/info-loader.h"
#include "load/inventory-loader.h"
#include "load/item/item-loader-factory.h"
#include "load/load-util.h"
#include "load/load-zangband.h"
#include "load/lore-loader.h"
#include "load/old/item-loader-savefile50.h"
#include "load/old/load-v1-5-0.h"
#include "load/old/load-v1-7-0.h"
#include "load/option-loader.h"
#include "load/player-info-loader.h"
#include "load/quest-loader.h"
#include "load/store-loader.h"
#include "load/world-loader.h"
#include "player-base/player-class.h"
#include "player-info/class-info.h"
#include "player-info/race-info.h"
#include "player/player-personality.h"
#include "player/player-sex.h"
#include "player/race-info-table.h"
#include "system/angband-exceptions.h"
#include "system/angband-system.h"
#include "system/angband-version.h"
#include "system/artifact/artifact-definition.h"
#include "system/artifact/artifact-list.h"
#include "system/artifact/artifact-record.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/inner-game-data.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "system/system-variables.h"
#include "term/z-util.h"
#include "util/angband-files.h"
#include "util/enum-converter.h"
#include "util/finalizer.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <fmt/format.h>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {
constexpr auto MSG_CANNOT_OPEN = _("セーブファイルを開けません", "Cannot open savefile");
constexpr auto MSG_CANNOT_READ = _("セーブファイルを読めません", "Cannot read savefile");
constexpr auto MSG_INVALID_VERSION = _("異常なバージョンが検出されました", "Invalid version is detected");

/*!
 * @brief 既知の固定アーティファクトIDを収集する（V26未満のセーブデータ用）
 */
auto collect_known_fixed_artifacts_old(PlayerType *player_ptr)
{
    const auto &artifacts = ArtifactList::get_instance();
    const auto comparer = [&artifacts](auto id1, auto id2) { return artifacts.order(id1, id2); };
    std::set<FixedArtifactId, decltype(comparer)> fa_ids(comparer);
    for (const auto &[fa_id, record] : ArtifactRecords::get_instance()) {
        if (!record.get_generated()) {
            continue;
        }

        fa_ids.insert(fa_id);
    }

    if (!player_ptr->is_dead) {
        const auto &floor = *player_ptr->current_floor_ptr;
        for (const auto &pos : floor.get_area()) {
            const auto &grid = floor.get_grid(pos);
            for (const auto this_o_idx : grid.o_idx_list) {
                const auto &item = *floor.o_list[this_o_idx];
                if (!item.is_fixed_artifact() || item.is_known()) {
                    continue;
                }

                fa_ids.erase(item.fa_id);
            }
        }
    }

    for (const auto i_idx : INVEN_ALL_SLOTS) {
        const auto &item = *player_ptr->inventory[i_idx];
        if (!item.is_valid()) {
            continue;
        }

        if (!item.is_fixed_artifact()) {
            continue;
        }

        if (item.is_known()) {
            continue;
        }

        fa_ids.erase(item.fa_id);
    }

    return fa_ids;
}
}

/*!
 * @brief 変愚蛮怒 v2.1.3で追加された街とクエストについて読み込む
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return エラーコード
 * @details 旧海底都市クエスト (クエストNo.18)は廃止済
 */
static errr load_town_quest(PlayerType *player_ptr)
{
    if (h_older_than(2, 1, 3)) {
        return 0;
    }

    auto load_town_result = load_town();
    if (load_town_result != 0) {
        return load_town_result;
    }

    auto [max_quests_load, max_rquests_load] = load_quest_info();
    analyze_quests(player_ptr, max_quests_load, max_rquests_load);
    if (h_older_than(1, 7, 0, 6)) {
        auto &quests = QuestList::get_instance();
        quests.get_quest(i2enum<QuestId>(OLD_QUEST_WATER_CAVE)) = {};
        quests.get_quest(i2enum<QuestId>(OLD_QUEST_WATER_CAVE)).status = QuestStatusType::UNTAKEN;
    }

    load_wilderness_info(player_ptr);
    return analyze_wilderness();
}

/*!
 * @brief 合計のプレイ時間をロードする
 */
static void rd_total_play_time()
{
    if (loading_savefile_version_is_older_than(4)) {
        return;
    }

    InnerGameData::get_instance().set_total_play_time(rd_u32b());
}

/*!
 * @brief 勝利した職業フラグをロードする
 */
static void rd_winner_class()
{
    if (loading_savefile_version_is_older_than(4)) {
        return;
    }

    auto &igd = InnerGameData::get_instance();
    EnumClassFlagGroup<PlayerClassType> winner_classes{};
    rd_FlagGroup(winner_classes, rd_byte);
    igd.set_won_classes(winner_classes);
    EnumClassFlagGroup<PlayerClassType> retired_classes{};
    rd_FlagGroup(retired_classes, rd_byte);
    igd.set_retired_classes(retired_classes);
}

static void load_player_world(PlayerType *player_ptr)
{
    rd_total_play_time();
    rd_winner_class();
    rd_base_info(player_ptr);
    rd_player_info(player_ptr);
    preserve_mode = rd_bool();
    AngbandSystem::get_instance().set_awaiting_report_score(rd_bool());
    rd_dummy2();
    rd_global_configurations(player_ptr);
    rd_extra(player_ptr);

    if (player_ptr->energy_need < -999) {
        player_ptr->timewalk = true;
    }

    load_note(_("特別情報をロードしました", "Loaded extra information"));
}

static errr load_hp(PlayerType *player_ptr)
{
    auto tmp16u = rd_u16b();
    if (tmp16u > PY_MAX_LEVEL) {
        load_note(fmt::format(_("ヒットポイント配列が大きすぎる({})！", "Too many ({}) hitpoint entries!"), tmp16u));
        return 25;
    }

    for (auto i = 0; i < tmp16u; i++) {
        player_ptr->player_hp[i] = rd_s16b();
    }

    return 0;
}

static void load_spells(PlayerType *player_ptr)
{
    player_ptr->spell_learned1 = rd_u32b();
    player_ptr->spell_learned2 = rd_u32b();
    player_ptr->spell_worked1 = rd_u32b();
    player_ptr->spell_worked2 = rd_u32b();
    player_ptr->spell_forgotten1 = rd_u32b();
    player_ptr->spell_forgotten2 = rd_u32b();
    if (h_older_than(0, 0, 5)) {
        set_zangband_learnt_spells(player_ptr);
    } else {
        player_ptr->learned_spells = rd_s16b();
    }

    if (h_older_than(0, 0, 6)) {
        player_ptr->add_spells = 0;
    } else {
        player_ptr->add_spells = rd_s16b();
    }
}

static errr verify_checksum()
{
    auto n_v_check = v_check;
    if (rd_u32b() == n_v_check) {
        return 0;
    }

    load_note(_("チェックサムがおかしい", "Invalid checksum"));
    return 11;
}

static errr verify_encoded_checksum()
{
    auto n_x_check = x_check;
    if (rd_u32b() == n_x_check) {
        return 0;
    }

    load_note(_("エンコードされたチェックサムがおかしい", "Invalid encoded checksum"));
    return 11;
}

static errr verify_savedata()
{
    const auto checksum_result = verify_checksum();
    if (checksum_result != 0) {
        return checksum_result;
    }

    return verify_encoded_checksum();
}

/*!
 * @brief セーブファイル読み込み処理の実体 / Actually read the savefile
 * @return 解析できればエラーコード (0なら成功、それ以外なら続きをプレイできないデータ)、解析できなければその理由
 */
static tl::expected<errr, std::string> exe_reading_savefile(PlayerType *player_ptr)
{
    if (!rd_version_info()) {
        return tl::unexpected(MSG_INVALID_VERSION);
    }

    if (!loading_savefile_version_is_older_than(SAVEFILE_VERSION + 1)) {
        return tl::unexpected(_("セーブデータのバージョンが新しすぎます", "Savefile version is too new"));
    }

    rd_dummy3();
    rd_system_info();
    load_lore();
    auto item_loader = ItemLoaderFactory::create_loader();
    item_loader->load_item();
    auto load_town_quest_result = load_town_quest(player_ptr);
    if (load_town_quest_result != 0) {
        return load_town_quest_result;
    }

    load_note(_("クエスト情報をロードしました", "Loaded Quests"));
    if (loading_savefile_version_is_older_than(26)) {
        item_loader->load_artifact_older_than_26();
    }

    load_player_world(player_ptr);
    auto load_hp_result = load_hp(player_ptr);
    if (load_hp_result != 0) {
        return load_hp_result;
    }

    sp_ptr = &sex_info[player_ptr->psex];
    rp_ptr = &race_info[enum2i(player_ptr->prace)];
    cp_ptr = &class_info.at(player_ptr->pclass);
    ap_ptr = &personality_info[player_ptr->ppersonality];

    set_zangband_class(player_ptr);
    auto short_pclass = enum2i(player_ptr->pclass);
    mp_ptr = &class_magics_info[short_pclass];

    load_spells(player_ptr);
    if (PlayerClass(player_ptr).equals(PlayerClassType::MINDCRAFTER)) {
        player_ptr->add_spells = 0;
    }

    auto load_inventory_result = load_inventory(player_ptr);
    if (load_inventory_result != 0) {
        return load_inventory_result;
    }

    load_store(player_ptr);
    player_ptr->pet_follow_distance = rd_s16b();
    if (h_older_than(0, 4, 10)) {
        set_zangband_pet(player_ptr);
    } else {
        player_ptr->pet_extra_flags = rd_u16b();
    }

    if (!h_older_than(1, 0, 9)) {
        screen_dump = rd_string();
    }

    auto restore_dungeon_result = restore_dungeon(player_ptr);
    if (restore_dungeon_result != 0) {
        return restore_dungeon_result;
    }

    if (h_older_than(1, 7, 0, 6)) {
        remove_water_cave(player_ptr);
    }

    if (loading_savefile_version_is_older_than(26)) {
        auto &artifact_records = ArtifactRecords::get_instance();
        const auto known_fixed_artifacts = collect_known_fixed_artifacts_old(player_ptr);
        for (const auto fa_id : known_fixed_artifacts) {
            artifact_records.set_generated(fa_id, true);
            artifact_records.set_known(fa_id);
            artifact_records.set_identified(fa_id);
        }

        return verify_savedata();
    }

    rd_artifact_records();
    return verify_savedata();
}

/*!
 * @brief セーブファイル読み込み処理 (UIDチェック等含む) / Reading the savefile (including UID check)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 解析できればエラーコード (0なら成功、それ以外なら続きをプレイできないデータ)、解析できなければその理由
 */
static tl::expected<errr, std::string> rd_savefile(PlayerType *player_ptr)
{
    safe_setuid_grab();
    auto ifs = open_ifstream(savefile, std::ios::binary);
    safe_setuid_drop();
    if (!ifs) {
        return tl::unexpected(MSG_CANNOT_OPEN);
    }

    loading_savefile = &ifs;
    const auto finalizer = util::make_finalizer([] { loading_savefile = nullptr; });
    try {
        auto result = exe_reading_savefile(player_ptr);
        if (ifs.bad()) {
            result = tl::unexpected<std::string>(MSG_CANNOT_READ);
        }

        return result;
    } catch (SaveDataNotSupportedException const &e) {
        msg_print(e.what());
        return 1;
    }
}

/*!
 * @brief 死亡した、または互換性のないセーブデータを読み込んだ時にやりなおさせる
 * @param plyaer_ptr プレイヤーへの参照ポインタ
 * @param new_game 新しくゲームを始めさせるフラグ
 */
static void reset_save_data(PlayerType *player_ptr, bool *new_game)
{
    *new_game = true;
    player_ptr->is_dead = false;
}

/*!
 * @brief 続きをプレイできないセーブデータを読み込んだ時に、最初からやり直すかを尋ねる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param new_game 新しくゲームを始めさせるフラグ
 * @details やり直さない場合はゲームを終了する
 */
static void on_read_save_data_not_supported(PlayerType *player_ptr, bool *new_game)
{
    auto mes_not_play = _("このセーブデータの続きをプレイすることはできません。", "You can't play the rest of the game from this save data.");
    auto mes_check_restart = _("最初からプレイを始めますか？(モンスターの思い出は引き継がれます)", "Play from the beginning? (Monster recalls will be inherited.) ");
    msg_print(mes_not_play);
    msg_erase();
    if (!input_check(mes_check_restart)) {
        msg_print(_("ゲームを終了します。", "Exit the game."));
        msg_erase();

        // 利用者が終了を選んだのでエラーではない
        quit("");
    }

    AngbandSystem::get_instance().set_awaiting_report_score(false);
    reset_save_data(player_ptr, new_game);
}

/**
 * @brief セーブデータから引き継いでプレイできるかどうか調べる
 *
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 引き継ぎ可能ならtrue、そうでなければfalseを返す
 */
static bool can_takeover_savefile(PlayerType *player_ptr)
{
    if (loading_savefile_version_is_older_than(8) && PlayerClass(player_ptr).equals(PlayerClassType::SMITH)) {
        return false;
    }

    return true;
}

/*!
 * @brief セーブファイルの先頭を読み、変愚蛮怒のセーブファイルであるかを調べる
 * @return 変愚蛮怒のセーブファイルであれば成功、そうでなければ失敗の理由
 * @details 変愚蛮怒のセーブファイルであれば、セーブファイルのエンコードキーを設定する
 */
static tl::expected<void, std::string> verify_savefile_header()
{
    const auto fd = fd_open(savefile, O_RDONLY);
    if (fd < 0) {
        return tl::unexpected(MSG_CANNOT_OPEN);
    }

    // バリアント名長1バイト+バージョン番号4バイト+セーブファイルエンコードキー1バイト == 6バイト.
    constexpr auto variant_length = static_cast<char>(VARIANT_NAME.length());
    constexpr auto version_length = variant_length + 6;
    char tmp_ver[version_length]{};
    const auto read_result = fd_read(fd, tmp_ver, version_length);
    (void)fd_close(fd);
    if (read_result) {
        return tl::unexpected(MSG_CANNOT_READ);
    }

    // v0.0.X～v3.0.0 Alpha51までは、セーブデータの第1バイトがFAKE_MAJOR_VERというZangbandと互換性を取ったバージョン番号フィールドだった.
    // v3.0.0 Alpha52以降は、バリアント名の長さフィールドとして再定義した.
    // 10～13はその名残。変愚蛮怒から更にバリアントを切ったらこの評価は不要.
    auto &system = AngbandSystem::get_instance();
    const auto tmp_major = tmp_ver[0];
    if (tmp_major == variant_length) {
        if (std::string_view(&tmp_ver[1], variant_length) != VARIANT_NAME) {
            return tl::unexpected(_("セーブデータのバリアントは変愚蛮怒以外です", "The variant of save data is other than Hengband"));
        }

        system.savefile_key = tmp_ver[version_length - 1];
        return {};
    }

    if ((10 <= tmp_major) && (tmp_major <= 13)) {
        system.savefile_key = tmp_ver[3];
        return {};
    }

    return tl::unexpected(MSG_INVALID_VERSION);
}

/*!
 * @brief セーブファイルの読み込み中に発生したエラーのメッセージを作る
 * @param what エラーの内容
 * @return エラーメッセージ
 */
static std::string make_reading_error_message(const std::string &what)
{
    const auto &system = AngbandSystem::get_instance();
    constexpr auto fmt = _("エラー({})がバージョン {} 用セーブファイル読み込み中に発生。", "Error ({}) reading {} savefile.");
    return fmt::format(fmt, what, system.build_version_expression(VersionExpression::WITH_EXTRA));
}

/*!
 * @brief セーブデータ読み込みのメインルーチン /
 * Attempt to Load a "savefile"
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param new_game セーブデータの新規作成が必要か否か
 * @return セーブデータが読み込めれば成功、読み込めなければ失敗の理由
 * @details 失敗の理由は呼び出し元が表示する
 */
tl::expected<void, std::string> load_savedata(PlayerType *player_ptr, bool *new_game)
{
    AngbandWorld::get_instance().game_turn = 0;
    player_ptr->is_dead = false;
    if (savefile.empty()) {
        return {};
    }

    const auto &savefile_str = savefile.string();
#ifndef _WIN32
    if (access(savefile_str.data(), 0) < 0) {
        msg_print(_("セーブファイルがありません。", "Savefile does not exist."));
        msg_erase();
        *new_game = true;
        return {};
    }
#endif

    if (const auto result = verify_savefile_header(); !result) {
        return tl::unexpected(fmt::format("{}: {}", result.error(), savefile_str));
    }

    term_clear();
    const auto read_result = rd_savefile(player_ptr);
    if (!read_result) {
        return tl::unexpected(make_reading_error_message(read_result.error()));
    }

    if (*read_result != 0) {
        on_read_save_data_not_supported(player_ptr, new_game);
        return {};
    }

    auto &world = AngbandWorld::get_instance();
    if (!world.game_turn) {
        return tl::unexpected(make_reading_error_message(_("セーブファイルが壊れています", "Broken savefile")));
    }

    if (!can_takeover_savefile(player_ptr)) {
        on_read_save_data_not_supported(player_ptr, new_game);
        return {};
    }

    if (player_ptr->is_dead) {
        reset_save_data(player_ptr, new_game);
        return {};
    }

    world.character_loaded = true;
    auto tmp = counts_read(player_ptr, 2);
    if (tmp > player_ptr->count) {
        player_ptr->count = tmp;
    }

    const auto play_time = world.play_time.elapsed_sec();
    if (counts_read(player_ptr, 0) > play_time || counts_read(player_ptr, 1) == play_time) {
        counts_write(player_ptr, 2, ++player_ptr->count);
    }

    counts_write(player_ptr, 1, play_time);
    return {};
}
