/*!
 * @file scene-monster-mute.cpp
 * @brief モンスターBGMを止める期限を覚えるクラスの実装
 */

#include "main/scene-monster-mute.h"

SceneMonsterMute SceneMonsterMute::instance{};

/*!
 * @brief 唯一のインスタンスを返す
 * @return モンスターBGMの制限期限
 */
SceneMonsterMute &SceneMonsterMute::get_instance()
{
    return instance;
}

/*!
 * @brief 今から指定秒数のあいだモンスターBGMを止める
 * @param seconds 止める秒数
 * @param now 今の壁時計
 */
void SceneMonsterMute::mute_for(int seconds, time_t now)
{
    this->mute_until = static_cast<uint32_t>(now) + seconds;
}

/*!
 * @brief 制限期間中かを返す
 * @param now 今の壁時計
 * @return 期限より前ならば true
 */
bool SceneMonsterMute::is_muted(time_t now) const
{
    return this->mute_until > now;
}
