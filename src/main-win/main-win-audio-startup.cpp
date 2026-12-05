/*!
 * @file main-win-audio-startup.cpp
 * @brief 効果音と音楽の設定を反映する
 */

#include "main-win/main-win-audio-startup.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-sound.h"

/*!
 * @brief 効果音と音楽の設定を反映する
 * @details 音楽は指定があるときだけ初期化する。
 */
void AudioStartup::apply()
{
    change_sound_mode(arg_sound);
    use_music = arg_music;
    if (use_music) {
        init_music();
    }
}
