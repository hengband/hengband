/*!
 * @brief 攻撃コマンド処理
 * @date 2020/05/23
 * @author Hourier
 */

#include "cmd-action/cmd-attack.h"
#include "player-attack/player-melee-attack.h"
#include "util/point-2d.h"
#include "view/display-messages.h"

/*!
 * @brief プレイヤーの打撃処理メインルーチン
 * @param y 攻撃目標のY座標
 * @param x 攻撃目標のX座標
 * @param mode 発動中の剣術ID
 * @return 攻撃を受けたモンスターが死亡した場合TRUEを返す。攻撃しなかった場合はFALSEを返す。
 * @details 攻撃できるかの判定と、攻撃方法の振り分けは PlayerMeleeAttack が行う。
 */
bool do_cmd_attack(PlayerType *player_ptr, POSITION y, POSITION x, combat_options mode)
{
    return PlayerMeleeAttack(player_ptr, Pos2D(y, x), mode).execute();
}

/*!
 * @brief コマンドの対象のマスに立ちふさがっているモンスターを攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 対象のマスの座標
 * @details 扉を開けるなどのコマンドで、対象のマスにモンスターがいたときに使う。
 * ゲームのターンは do_cmd_attack() が消費する。
 */
void attack_blocking_monster(PlayerType *player_ptr, const Pos2D &pos)
{
    msg_print(_("モンスターが立ちふさがっている！", "There is a monster in the way!"));
    do_cmd_attack(player_ptr, pos.y, pos.x, HISSATSU_NONE);
}
