#pragma once
/*!
 * @file main-win-game-start.h
 * @date 2026/12/11
 * @author Hourier
 * @brief 端末の準備が済んだ後のゲーム初期化と、進行中かどうか
 * @details 進行のフラグはプロセスに 1 つ。メニューへ渡す値は、その場のコピーである。
 */

/*!
 * @brief ゲームとムービーの進行と、メニューを受け付けるかを持つ
 */
class AngbandSession {
public:
    AngbandSession(const AngbandSession &) = delete;
    AngbandSession(AngbandSession &&) = delete;
    AngbandSession &operator=(const AngbandSession &) = delete;
    AngbandSession &operator=(AngbandSession &&) = delete;

    static AngbandSession &get_instance();

    bool game_in_progress() const;
    void start_game();
    bool movie_in_progress() const;
    void start_movie();
    bool accepts_commands() const;
    void accept_commands();

private:
    AngbandSession() = default;

    static AngbandSession instance;

    bool playing = false; //!< ゲームの開始後
    bool watching_movie = false; //!< ムービーの再生中
    bool commands_accepted = false; //!< メニュー操作を受け付ける
};

void prepare_game_start(const bool shows_file_menu_prompt);
