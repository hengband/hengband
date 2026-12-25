#pragma once
/*!
 * @file terminal-request.h
 * @brief ゲーム本体がフロントエンドへ出す依頼
 * @details
 * 画面を消す、音を鳴らす、少し待つ、BGM を変える、といった仕事の番号である。
 * 値はムービーファイルが記録している番号と一致させる。記録の先頭バイトは 'x' のままである。
 */

/*!
 * @brief フロントエンドへ頼む仕事
 * @details
 * 第 2 引数の意味は依頼による。
 * EVENT は、待つなら 0 以外。待たないときは、イベントを 1 件処理したら 0、無ければ 0 以外を返す。
 * SHAPE は、カーソルを出すなら 0 以外。
 * FROSH は、書き出す行。
 * SOUND は、効果音の番号。
 * ALIVE は、ターミナルを動かすなら 0 以外、止めるなら 0。
 * LEVEL は、再開なら 0 以外、休止なら 0。
 * DELAY は、ミリ秒。
 * それ以外で第 2 引数を使う依頼は、曲の番号を渡す。使わない依頼は 0 を渡す。
 */
enum class TerminalRequest {
    EVENT = 1,
    FLUSH = 2,
    CLEAR = 3,
    SHAPE = 4,
    FROSH = 5,
    FRESH = 6,
    NOISE = 7,
    SOUND = 8,
    BORED = 9,
    REACT = 10,
    ALIVE = 11,
    LEVEL = 12,
    DELAY = 13,
    MUSIC_BASIC = 14,
    MUSIC_DUNGEON = 15,
    MUSIC_QUEST = 16,
    MUSIC_TOWN = 17,
    MUSIC_MONSTER = 18,
    MUSIC_MUTE = 19,
    SCENE = 20,
};
