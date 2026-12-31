/*!
 * @file scene-monster-mute.h
 * @brief モンスターBGMを止める期限を覚えるクラス
 * @details 壁時計の期限だけを持つ。誰が対象かは持たない。
 */

#pragma once

#include <cstdint>
#include <ctime>

/*!
 * @brief モンスターBGMの制限期限
 * @details 取得は get_instance() だけである。期限は time が返す壁時計と比べる。ゲームターンとは別である。
 */
class SceneMonsterMute {
public:
    SceneMonsterMute(const SceneMonsterMute &) = delete;
    SceneMonsterMute(SceneMonsterMute &&) = delete;
    SceneMonsterMute &operator=(const SceneMonsterMute &) = delete;
    SceneMonsterMute &operator=(SceneMonsterMute &&) = delete;

    static SceneMonsterMute &get_instance();

    void mute_for(int seconds, time_t now);
    bool is_muted(time_t now) const;

private:
    SceneMonsterMute() = default;

    static SceneMonsterMute instance;

    uint32_t mute_until = 0;
};
