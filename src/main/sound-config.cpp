/*!
 * @file sound-config.cpp
 * @brief 効果音の設定 (sound.cfg) の読み込みと、鳴らすファイルの選択 (Unix 系と Windows で共有する)
 */

#include "main/sound-config.h"
#include "main/sound-definitions-table.h"
#include "term/z-term.h"
#include "util/angband-files.h"
#include "util/enum-converter.h"
#include <string>

namespace {
/*!
 * @brief action-valに対応する[Sound]セクションのキー名を取得する
 * @param index "term_request()"の第2引数action-valに対応する値
 * @return 対応するキー名を返す
 */
tl::optional<std::string> sound_key_at(int index)
{
    const auto sk = i2enum<SoundKind>(index);
    if (sk >= SoundKind::MAX) {
        return tl::nullopt;
    }

    return sound_names.at(sk);
}
}

/*!
 * @brief 効果音の設定を読み込む
 * @param sound_dir 効果音の設定とファイルを置いたディレクトリ
 * @return 読み込んだ設定
 * @details "sound_debug.cfg" があればそれを、無ければ "sound.cfg" を読み込む。
 */
CfgData read_sound_cfg(const std::filesystem::path &sound_dir)
{
    const CfgReader reader(sound_dir, { "sound_debug.cfg", "sound.cfg" });
    return reader.read_sections({ { "Sound", enum2i(TerminalRequest::SOUND), sound_key_at } });
}

/*!
 * @brief 鳴らす効果音のファイルを設定から選ぶ
 * @param cfg_data 効果音の設定 (読み込んでいなければ tl::nullopt)
 * @param sound_dir 効果音の設定とファイルを置いたディレクトリ
 * @param val 効果音の種類 (SoundKind)
 * @return 鳴らすファイルのパス。設定を読み込んでいないか、その種類の効果音が設定に無ければ tl::nullopt
 * @details 候補が複数あれば、その中から無作為に選ぶ。
 */
tl::optional<std::filesystem::path> choose_sound_file(const tl::optional<CfgData> &cfg_data, const std::filesystem::path &sound_dir, int val)
{
    const auto filename = cfg_data ? cfg_data->get_rand(enum2i(TerminalRequest::SOUND), val) : tl::nullopt;
    if (!filename) {
        return tl::nullopt;
    }

    return path_build(sound_dir, *filename);
}
