/*!
 * @file music-config.cpp
 * @brief BGM の設定 (music.cfg) の読み込みと、再生する曲の選択 (Unix 系と Windows で共有する)
 */

#include "main/music-config.h"
#include "main/music-definitions-table.h"
#include "main/scene-table.h"
#include "main/sound-of-music.h"
#include "system/dungeon/dungeon-list.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/floor/town-list.h"
#include "system/monrace/monrace-list.h"
#include "term/z-term.h"
#include "util/angband-files.h"
#include "util/enum-converter.h"
#include <fmt/format.h>
#include <string>

namespace {
/*!
 * @brief action-valに対応する[Basic]セクションのキー名を取得する
 * @param index "term_request()"の第2引数action-valに対応する値
 * @return 対応するキー名を返す
 */
tl::optional<std::string> basic_key_at(int index)
{
    if (index >= MUSIC_BASIC_MAX) {
        return tl::nullopt;
    }

    return angband_music_basic_name[index];
}

/*!
 * @brief action-valに対応する[Dungeon]セクションのキー名を取得する
 * @param index "term_request()"の第2引数action-valに対応する値
 * @return 対応するキー名を返す
 */
tl::optional<std::string> dungeon_key_at(int index)
{
    if (index >= static_cast<int>(DungeonList::get_instance().size())) {
        return tl::nullopt;
    }

    return fmt::format("dungeon{:03}", index);
}

/*!
 * @brief action-valに対応する[Quest]セクションのキー名を取得する
 * @param index "term_request()"の第2引数action-valに対応する値
 * @return 対応するキー名を返す
 */
tl::optional<std::string> quest_key_at(int index)
{
    const auto &quests = QuestList::get_instance();
    if (index > enum2i(quests.rbegin()->first)) {
        return tl::nullopt;
    }

    return fmt::format("quest{:03}", index);
}

/*!
 * @brief action-valに対応する[Town]セクションのキー名を取得する
 * @param index "term_request()"の第2引数action-valに対応する値
 * @return 対応するキー名を返す
 */
tl::optional<std::string> town_key_at(int index)
{
    if (index >= static_cast<int>(TownList::get_instance().size())) {
        return tl::nullopt;
    }

    return fmt::format("town{:03}", index);
}

/*!
 * @brief action-valに対応する[Monster]セクションのキー名を取得する
 * @param index "term_request()"の第2引数action-valに対応する値
 * @return 対応するキー名を返す
 */
tl::optional<std::string> monster_key_at(int index)
{
    if (index >= static_cast<int>(MonraceList::get_instance().size())) {
        return tl::nullopt;
    }

    return fmt::format("monster{:04}", index);
}
}

/*!
 * @brief BGM の設定ファイルを読む CfgReader を作る
 * @param music_dir BGM の設定と曲を置いたディレクトリ
 * @return "music_debug.cfg" があればそれを、無ければ "music.cfg" を読む CfgReader
 */
CfgReader create_music_cfg_reader(const std::filesystem::path &music_dir)
{
    return CfgReader(music_dir, { "music_debug.cfg", "music.cfg" });
}

/*!
 * @brief BGM の設定を読み込む
 * @param reader create_music_cfg_reader() で作った CfgReader
 * @return 読み込んだ設定
 * @details モンスターの BGM が 1 つでも設定されていれば has_monster_music を立てる。
 * ダンジョン・クエスト・町・モンスターの一覧を使うので、init_angband() の後に呼ぶこと。
 */
CfgData read_music_cfg(const CfgReader &reader)
{
    auto cfg_data = reader.read_sections({
        { "Basic", enum2i(TerminalRequest::MUSIC_BASIC), basic_key_at },
        { "Dungeon", enum2i(TerminalRequest::MUSIC_DUNGEON), dungeon_key_at },
        { "Quest", enum2i(TerminalRequest::MUSIC_QUEST), quest_key_at },
        { "Town", enum2i(TerminalRequest::MUSIC_TOWN), town_key_at },
        { "Monster", enum2i(TerminalRequest::MUSIC_MONSTER), monster_key_at, &has_monster_music },
    });

    if (!has_monster_music) {
        for (int val = MUSIC_BASIC_UNIQUE; val <= MUSIC_BASIC_HIGHER_LEVEL_MONSTER; val++) {
            if (cfg_data.has_key(enum2i(TerminalRequest::MUSIC_BASIC), val)) {
                has_monster_music = true;
                break;
            }
        }
    }

    return cfg_data;
}

CurrentMusic::CurrentMusic()
    : music_type(TerminalRequest::MUSIC_MUTE)
{
}

/*!
 * @brief 曲の再生の要求を受け、新しく再生を始めるかを決める
 * @param cfg_data BGM の設定 (読み込んでいなければ tl::nullopt)
 * @param music_dir BGM の設定と曲を置いたディレクトリ
 * @param tr term_request() の依頼
 * @param val "term_request()"の第2引数action-val
 * @return どうするかと、START のときは再生する曲のパス
 * @details START のときは、再生中の曲としてこの曲を覚える。
 */
std::pair<MusicRequestResult, std::filesystem::path> CurrentMusic::request(const tl::optional<CfgData> &cfg_data, const std::filesystem::path &music_dir, TerminalRequest tr, int val)
{
    if ((this->music_type == tr) && (this->music_id == val)) {
        return { MusicRequestResult::ALREADY_PLAYING, {} };
    }

    const auto filename = cfg_data ? cfg_data->get_rand(enum2i(tr), val) : tl::nullopt;
    if (!filename) {
        return { MusicRequestResult::NOT_CONFIGURED, {} };
    }

    auto path_music = path_build(music_dir, *filename);
    if ((this->music_type != TerminalRequest::MUSIC_MUTE) && (this->music_path == path_music)) {
        return { MusicRequestResult::ALREADY_PLAYING, {} };
    }

    this->music_type = tr;
    this->music_id = val;
    this->music_path = path_music;
    return { MusicRequestResult::START, std::move(path_music) };
}

/*!
 * @brief 曲を止めたときに、再生中の曲を忘れる
 */
void CurrentMusic::reset()
{
    this->music_type = TerminalRequest::MUSIC_MUTE;
    this->music_id = 0;
    this->music_path.clear();
}

/*!
 * @brief 曲を再生していないかを返す
 * @return 再生していなければ true
 */
bool CurrentMusic::is_mute() const
{
    return this->music_type == TerminalRequest::MUSIC_MUTE;
}

/*!
 * @brief 場面に合う曲を再生する
 * @param val 場面の種類
 * @param play_music 曲を再生する関数 (再生できたら true を返す)
 * @details 場面の候補の先頭から順に再生を試み、再生できたら抜ける
 */
void play_music_for_scene(int val, bool (*play_music)(int, int))
{
    for (const auto &item : get_scene_type_list(val)) {
        if (play_music(item.type, item.val)) {
            break;
        }
    }
}
