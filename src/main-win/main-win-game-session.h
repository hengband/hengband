#pragma once
/*!
 * @file main-win-game-session.h
 * @brief 開始待ち、ゲームの開始、終了
 * @details windows.h はここには置かない。メッセージループ、play_game、quit は .cpp に置く。
 */

//! ユーザーが開始を選んだ後のゲーム
class GameSession {
public:
    static void wait();
    static void play();
    static void finish();
};
