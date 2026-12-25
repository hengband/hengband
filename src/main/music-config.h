/*!
 * @file music-config.h
 * @brief BGM の設定 (music.cfg) の読み込みと、再生する曲の選択 (Unix 系と Windows で共有する)
 */

#pragma once

#include "main/cfg-reader.h"
#include "term/terminal-request.h"
#include <filesystem>
#include <tl/optional.hpp>
#include <utility>

CfgReader create_music_cfg_reader(const std::filesystem::path &music_dir);
CfgData read_music_cfg(const CfgReader &reader);

//! 再生の要求に対して、どうするか
enum class MusicRequestResult {
    ALREADY_PLAYING, //!< 要求された曲 (と同じファイル) を再生しているので、そのまま続ける
    NOT_CONFIGURED, //!< 要求された曲が設定されていない
    START, //!< 新しく再生を始める
};

/*!
 * @brief 再生中の BGM を覚えておき、再生の要求ごとに新しく鳴らす曲を選ぶ
 * @details 曲を実際に鳴らす・止めるのは環境ごとの処理が行う
 */
class CurrentMusic {
public:
    CurrentMusic();
    std::pair<MusicRequestResult, std::filesystem::path> request(const tl::optional<CfgData> &cfg_data, const std::filesystem::path &music_dir, TerminalRequest tr, int val);
    void reset();
    bool is_mute() const;

private:
    TerminalRequest music_type; //!< 再生していなければ MUSIC_MUTE
    int music_id = 0;
    std::filesystem::path music_path;
};

void play_music_for_scene(int val, bool (*play_music)(int, int));
