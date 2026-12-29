/*!
 * @file player-processor.cpp
 * @brief プレイヤーの手番の処理
 */

#include "core/player-processor.h"
#include "action/run-execution.h"
#include "action/travel-execution.h"
#include "bot/bot-json-output.h"
#include "cmd-io/cmd-save.h"
#include "core/disturbance.h"
#include "core/special-internal-keys.h"
#include "core/speed-table.h"
#include "core/stuff-handler.h"
#include "core/window-redrawer.h"
#include "floor/floor-save-util.h"
#include "floor/floor-util.h"
#include "floor/geometry.h"
#include "game-option/cheat-options.h"
#include "game-option/disturbance-options.h"
#include "game-option/map-screen-options.h"
#include "grid/grid.h"
#include "inventory/pack-overflow.h"
#include "io/cursor.h"
#include "io/input-key-acceptor.h"
#include "io/input-key-processor.h"
#include "io/input-key-requester.h"
#include "mind/mind-force-trainer.h"
#include "mind/mind-sniper.h"
#include "monster-floor/monster-generator.h"
#include "monster-floor/place-monster-types.h"
#include "monster/monster-describer.h"
#include "monster/monster-list.h"
#include "monster/monster-timed-effects.h"
#include "monster/monster-update.h"
#include "monster/monster-util.h"
#include "mutation/mutation-investor-remover.h"
#include "player-base/player-class.h"
#include "player-base/player-dancer.h"
#include "player-info/bluemage-data.h"
#include "player-info/mane-data-type.h"
#include "player-info/samurai-data-type.h"
#include "player-info/sniper-data-type.h"
#include "player-status/player-energy.h"
#include "player/attack-defense-types.h"
#include "player/eldritch-horror.h"
#include "player/player-skill.h"
#include "realm/realm-song.h"
#include "spell-kind/spells-random.h"
#include "spell-realm/spells-crusade.h"
#include "spell-realm/spells-hex.h"
#include "spell-realm/spells-song.h"
#include "status/action-setter.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/floor/wilderness-grid.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "term/screen-processor.h"
#include "timed-effect/timed-effects.h"
#include "tracking/health-bar-tracker.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "view/original-tiles.h"
#include "world/world-turn-processor.h"

bool load = true;
bool can_save = false;

static void process_fishing(PlayerType *player_ptr)
{
    term_request(TerminalRequest::DELAY, 10);
    if (one_in_(1000)) {
        bool success = false;
        get_mon_num_prep_enum(*player_ptr->current_floor_ptr, MonraceHook::FISHING);
        const auto &floor = *player_ptr->current_floor_ptr;
        const auto wild_level = WildernessGrids::get_instance().get_player_grid().get_level();
        const auto level = floor.is_underground() ? floor.dun_level : wild_level;
        const auto r_idx = get_mon_num(*player_ptr->current_floor_ptr, 0, level, PM_NONE);
        msg_erase();
        if (MonraceList::is_valid(r_idx) && one_in_(2)) {
            const auto pos = player_ptr->get_neighbor(player_ptr->fishing_dir);
            if (auto m_idx = place_specific_monster(player_ptr, pos.y, pos.x, r_idx, PM_NO_KAGE)) {
                const auto m_name = monster_desc(player_ptr, floor.m_list[*m_idx], 0);
                msg_print(_("{}が釣れた！", "You have a good catch!"), m_name);
                success = true;
            }
        }

        if (!success) {
            msg_print(_("餌だけ食われてしまった！くっそ～！", "Damn!  The fish stole your bait!"));
        }

        disturb(player_ptr, false, true);
    }
}

bool continuous_action_running(PlayerType *player_ptr)
{
    return player_ptr->running || Travel::get_instance().is_ongoing() || command_rep || (player_ptr->action == ACTION_REST) || (player_ptr->action == ACTION_FISH);
}

/*!
 * @brief プレイヤーの手番の始めに、時刻を表示し、画面の描き方を入力待ちに合わせる
 * @param player_ptr プレイヤーへの参照ポインタ
 */
static void prepare_turn_display(PlayerType *player_ptr)
{
    if (!command_rep) {
        WorldTurnProcessor(player_ptr).print_time();
    }

    if (fresh_once && (continuous_action_running(player_ptr) || !command_rep)) {
        stop_term_fresh();
    }
}

/*!
 * @brief プレイヤーの手番の頭の処理 (行動力の充填と、手番ごとの効果の経過)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return プレイヤーの手番が来たら true
 * @details 突然変異の獲得・太古の怨念の発動と、闘技場の観戦中のモンスターの表示は、
 * 行動力を充填する前に呼ばれるたびに行う。手番が来なければ、その後の処理は行わずに false を返す。
 */
static bool start_player_turn(PlayerType *player_ptr)
{
    if (player_ptr->hack_mutation) {
        msg_print(_("何か変わった気がする！", "You feel different!"));
        (void)gain_mutation(player_ptr, 0);
        player_ptr->hack_mutation = false;
    }

    if (player_ptr->invoking_midnight_curse) {
        int count = 0;
        mark_monsters_present(*player_ptr->current_floor_ptr);
        activate_ty_curse(player_ptr, false, &count);
        player_ptr->invoking_midnight_curse = false;
    }

    const auto &system = AngbandSystem::get_instance();
    if (system.is_phase_out()) {
        for (MONSTER_IDX m_idx = 1; m_idx < player_ptr->current_floor_ptr->m_max; m_idx++) {
            auto &monster = player_ptr->current_floor_ptr->m_list[m_idx];
            if (!monster.is_valid()) {
                continue;
            }

            monster.mflag2.set({ MonsterConstantFlagType::MARK, MonsterConstantFlagType::SHOW });
            update_monster(player_ptr, m_idx, false);
        }

        WorldTurnProcessor(player_ptr).print_time();
    } else {
        player_ptr->energy_need -= speed_to_energy(player_ptr->pspeed);
    }

    if (player_ptr->energy_need > 0) {
        return false;
    }

    prepare_turn_display(player_ptr);

    if (player_ptr->resting < 0) {
        if (player_ptr->resting == COMMAND_ARG_REST_FULL_HEALING) {
            if ((player_ptr->chp == player_ptr->mhp) && (player_ptr->csp >= player_ptr->msp)) {
                set_action(player_ptr, ACTION_NONE);
            }
        } else if (player_ptr->resting == COMMAND_ARG_REST_UNTIL_DONE) {
            if (player_ptr->is_fully_healthy()) {
                set_action(player_ptr, ACTION_NONE);
            }
        }
    }

    if (player_ptr->action == ACTION_FISH) {
        process_fishing(player_ptr);
    }

    if (check_abort) {
        if (continuous_action_running(player_ptr)) {
            inkey_scan = true;
            if (inkey()) {
                flush();
                disturb(player_ptr, false, true);
                msg_print(_("中断しました。", "Canceled."));
            }
        }
    }

    const auto effects = player_ptr->effects();
    if (player_ptr->riding && !effects->confusion().is_active() && !effects->blindness().is_active()) {
        const auto &monster = player_ptr->current_floor_ptr->m_list[player_ptr->riding];
        const auto &monrace = monster.get_monrace();
        auto &floor = *player_ptr->current_floor_ptr;
        if (monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
            const auto m_name = monster_desc(player_ptr, monster, 0);
            (void)floor.set_monster_timed_effect(player_ptr->riding, MonsterTimedEffect::SLEEP, 0);
            msg_print(_("{}を起こした。", "You have woken {} up."), m_name);
        }

        if (monster.has_timed_effect(MonsterTimedEffect::STUN)) {
            if (floor.set_monster_timed_effect(player_ptr->riding, MonsterTimedEffect::STUN, (randint0(monrace.level) < player_ptr->skill_exp[PlayerSkillKindType::RIDING]) ? 0 : (monster.get_timed_effect(MonsterTimedEffect::STUN) - 1))) {
                const auto m_name = monster_desc(player_ptr, monster, 0);
                msg_print(_("{}を朦朧状態から立ち直らせた。", "{} is no longer stunned."), str_upcase_first(m_name));
            }
        }

        if (monster.has_timed_effect(MonsterTimedEffect::CONFUSION)) {
            if (floor.set_monster_timed_effect(player_ptr->riding, MonsterTimedEffect::CONFUSION, (randint0(monrace.level) < player_ptr->skill_exp[PlayerSkillKindType::RIDING]) ? 0 : (monster.get_timed_effect(MonsterTimedEffect::CONFUSION) - 1))) {
                const auto m_name = monster_desc(player_ptr, monster, 0);
                msg_print(_("{}を混乱状態から立ち直らせた。", "{} is no longer confused."), str_upcase_first(m_name));
            }
        }

        if (monster.has_timed_effect(MonsterTimedEffect::FEAR)) {
            if (floor.set_monster_timed_effect(player_ptr->riding, MonsterTimedEffect::FEAR, (randint0(monrace.level) < player_ptr->skill_exp[PlayerSkillKindType::RIDING]) ? 0 : (monster.get_timed_effect(MonsterTimedEffect::FEAR) - 1))) {
                const auto m_name = monster_desc(player_ptr, monster, 0);
                msg_print(_("{}を恐怖から立ち直らせた。", "{} is no longer fearful."), str_upcase_first(m_name));
            }
        }

        handle_stuff(player_ptr);
    }

    if (player_ptr->lightspeed) {
        set_lightspeed(player_ptr, player_ptr->lightspeed - 1, true);
    }

    auto &dur = DeferredUpdateRequests::get_instance();
    if (PlayerClass(player_ptr).equals(PlayerClassType::FORCETRAINER) && get_current_ki(player_ptr)) {
        if (get_current_ki(player_ptr) < 40) {
            set_current_ki(player_ptr, true, 0);
        } else {
            set_current_ki(player_ptr, false, -40);
        }
        dur.set_flag(StatusRecalculatingFlag::BONUS);
    }

    if (player_ptr->action == ACTION_LEARN) {
        int32_t cost = 0L;
        uint32_t cost_frac = (player_ptr->msp + 30L) * 256L;
        s64b_lshift(&cost, &cost_frac, 16);
        if (s64b_cmp(player_ptr->csp, player_ptr->csp_frac, cost, cost_frac) < 0) {
            player_ptr->csp = 0;
            player_ptr->csp_frac = 0;
            set_action(player_ptr, ACTION_NONE);
        } else {
            s64b_sub(&(player_ptr->csp), &(player_ptr->csp_frac), cost, cost_frac);
        }

        dur.set_flag(MainWindowRedrawingFlag::MP);
    }

    if (PlayerClass(player_ptr).samurai_stance_is(SamuraiStanceType::MUSOU)) {
        if (player_ptr->csp < 3) {
            set_action(player_ptr, ACTION_NONE);
        } else {
            player_ptr->csp -= 2;
            dur.set_flag(MainWindowRedrawingFlag::MP);
        }
    }

    return true;
}

/*!
 * @brief プレイヤーの行動処理 / Process the player
 * @details セーブを読み込んだ直後に行動力が残っていれば、^S など手番の途中でセーブしている。
 * 手番の頭の処理はセーブの前に済んでいるので、もう一度行わずに入力待ちから再開する。
 * @note
 * Notice the annoying code to handle "pack overflow", which\n
 * must come first just in case somebody manages to corrupt\n
 * the savefiles by clever use of menu commands or something.\n
 */
void process_player(PlayerType *player_ptr)
{
    // 闘技場の観戦中は、読み込むと process_dungeon() が行動力を 0 にする (手番の途中のセーブではない)
    const auto &system = AngbandSystem::get_instance();
    const auto resumes_turn = load && (player_ptr->energy_need <= 0) && !system.is_phase_out();
    load = false;
    if (resumes_turn) {
        prepare_turn_display(player_ptr);
    } else if (!start_player_turn(player_ptr)) {
        return;
    }

    const auto effects = player_ptr->effects();
    auto &dur = DeferredUpdateRequests::get_instance();

    /*** Handle actual user input ***/
    while (player_ptr->energy_need <= 0) {
        dur.set_flag(SubWindowRedrawingFlag::PLAYER);
        player_ptr->sutemi = false;
        player_ptr->counter = false;
        player_ptr->now_damaged = false;

        update_monsters(player_ptr);
        PlayerDancer(player_ptr).update_stage();
        handle_stuff_with_inventory_arrangement(player_ptr);
        window_stuff_including_deferred(player_ptr);
        move_cursor_relative(player_ptr->y, player_ptr->x);
        if (fresh_before) {
            term_fresh_force();
        }

        pack_overflow(player_ptr);
        if (!command_new) {
            command_see = false;
        }

        PlayerEnergy energy(player_ptr);
        energy.reset_player_turn();
        const auto is_knocked_out = effects->stun().is_knocked_out();
        const auto is_paralyzed = effects->paralysis().is_active();
        if (system.is_phase_out()) {
            move_cursor_relative(player_ptr->y, player_ptr->x);
            command_cmd = SPECIAL_KEY_BUILDING;
            process_command(player_ptr);
        } else if ((is_paralyzed || is_knocked_out) && !cheat_immortal) {
            energy.set_player_turn_energy(100);
        } else if (player_ptr->action == ACTION_REST) {
            if (player_ptr->resting > 0) {
                player_ptr->resting--;
                if (!player_ptr->resting) {
                    set_action(player_ptr, ACTION_NONE);
                }

                dur.set_flag(MainWindowRedrawingFlag::ACTION);
            }

            energy.set_player_turn_energy(100);
        } else if (player_ptr->action == ACTION_FISH) {
            energy.set_player_turn_energy(100);
        } else if (player_ptr->running) {
            run_step(player_ptr, Direction::none());
        } else if (auto &travel = Travel::get_instance(); travel.is_ongoing()) {
            travel.step(player_ptr);
        } else if (command_rep) {
            command_rep--;
            dur.set_flag(MainWindowRedrawingFlag::ACTION);
            redraw_stuff(player_ptr);
            msg_flag = false;
            prt("", 0, 0);
            mark_monsters_present(*player_ptr->current_floor_ptr);
            process_command(player_ptr);
        } else {
            // 自動セーブは、一定ターン毎なら時刻になったら、新しい階に入るときなら階を移る処理の途中で要求だけを記録し、
            // ここ (コマンドの入力待ち) で行う。
            // 休憩・走り・トラベル・コマンドの繰り返し・釣りの途中や、麻痺・気絶している間はここに来ないので、終わるまで後回しになり、
            // 途中の状態 (走りの進み方やトラベルの行程など) をセーブに残さない。キーマップやマクロの残りのキーや、店に入るなど
            // 次のコマンドが決まっているときも、セーブされず読み込むと失われるので、決まっていない入力待ちまで後回しにする。
            // ただし、入力を捨てる予約 (inkey_xtra) があるときは、残りのキーも次の入力の前に捨てられるので後回しにしない。
            // 自動セーブはゲームの状態を変えないので、後回しにしても以後の展開は変わらない
            const auto has_pending_keys = !inkey_xtra && ((inkey_next && *inkey_next) || macro_running());
            if (!command_new && !has_pending_keys) {
                do_requested_auto_save(player_ptr);
            }

            move_cursor_relative(player_ptr->y, player_ptr->x);

            static constexpr auto flags = {
                SubWindowRedrawingFlag::SIGHT_MONSTERS,
                SubWindowRedrawingFlag::PETS,
            };
            dur.set_flags(flags);
            window_stuff(player_ptr);

            can_save = true;
            output_bot_json_snapshot(player_ptr);
            InputKeyRequestor(player_ptr, false).request_command();
            can_save = false;
            mark_monsters_present(*player_ptr->current_floor_ptr);
            process_command(player_ptr);
        }

        pack_overflow(player_ptr);
        if (player_ptr->energy_use) {
            if (player_ptr->timewalk || player_ptr->energy_use > 400) {
                player_ptr->energy_need += player_ptr->energy_use * TURNS_PER_TICK / 10;
            } else {
                player_ptr->energy_need += (int16_t)((int32_t)player_ptr->energy_use * ENERGY_NEED() / 100L);
            }

            if (effects->hallucination().is_active()) {
                dur.request_map_redrawing();
            }

            // 感知の印は下で行動ごとに外すので、途切れないよう外す前に感知し直すか、印を保つ
            check_emission(player_ptr);
            keep_detection_song_marks(player_ptr);
            original_tiles::advance_liquid_animation(*player_ptr);
            for (MONSTER_IDX m_idx = 1; m_idx < player_ptr->current_floor_ptr->m_max; m_idx++) {
                auto &monster = player_ptr->current_floor_ptr->m_list[m_idx];
                if (!monster.is_valid()) {
                    continue;
                }

                const auto &monrace = monster.get_apparent_monrace();

                // モンスターのシンボル/カラーの更新
                if (monster.ml && monrace.visual_flags.has_any_of({ MonsterVisualType::MULTI_COLOR, MonsterVisualType::SHAPECHANGER })) {
                    lite_spot(player_ptr, monster.get_position());
                }

                // 出現して即魔法を使わないようにするフラグを落とす処理
                if (monster.mflag.has(MonsterTemporaryFlagType::PREVENT_MAGIC)) {
                    monster.mflag.reset(MonsterTemporaryFlagType::PREVENT_MAGIC);
                }

                if (monster.mflag.has(MonsterTemporaryFlagType::SANITY_BLAST)) {
                    monster.mflag.reset(MonsterTemporaryFlagType::SANITY_BLAST);
                    sanity_blast(player_ptr, m_idx);
                }

                // 感知中のモンスターのフラグを落とす処理
                // 感知したターンはMFLAG2_SHOWを落とし、次のターンに感知中フラグのMFLAG2_MARKを落とす
                if (monster.mflag2.has(MonsterConstantFlagType::MARK)) {
                    if (monster.mflag2.has(MonsterConstantFlagType::SHOW)) {
                        monster.mflag2.reset(MonsterConstantFlagType::SHOW);
                    } else {
                        monster.mflag2.reset(MonsterConstantFlagType::MARK);
                        monster.ml = false;
                        update_monster(player_ptr, m_idx, false);
                        HealthBarTracker::get_instance().set_flags_if_shown(m_idx, monster);

                        lite_spot(player_ptr, monster.get_position());
                    }
                }
            }

            if (PlayerClass(player_ptr).equals(PlayerClassType::IMITATOR)) {
                auto mane_data = PlayerClass(player_ptr).get_specific_data<mane_data_type>();
                const auto player_level = PlayerLevel::get_instance().current();
                if (static_cast<int>(mane_data->mane_list.size()) > (player_level > 44 ? 3 : player_level > 29 ? 2
                                                                                                               : 1)) {
                    mane_data->mane_list.pop_front();
                }

                mane_data->new_mane = false;
                dur.set_flag(MainWindowRedrawingFlag::IMITATION);
            }

            if (player_ptr->action == ACTION_LEARN) {
                auto mane_data = PlayerClass(player_ptr).get_specific_data<BluemageData>();
                mane_data->new_magic_learned = false;
                dur.set_flag(MainWindowRedrawingFlag::ACTION);
            }

            if (player_ptr->timewalk && (player_ptr->energy_need > -1000)) {
                dur.request_monster_update_and_map_redrawing();
                msg_print(_("「時は動きだす…」", "You feel time flowing around you once more."));
                msg_erase();
                player_ptr->timewalk = false;
                player_ptr->energy_need = ENERGY_NEED();

                handle_stuff(player_ptr);
            }
        }

        if (!player_ptr->playing || player_ptr->is_dead) {
            player_ptr->timewalk = false;
            break;
        }

        auto sniper_data = PlayerClass(player_ptr).get_specific_data<SniperData>();
        if (player_ptr->energy_use && sniper_data && sniper_data->reset_concent) {
            reset_concentration(player_ptr, true);
        }

        if (player_ptr->energy_use) {
            PlayerDancer(player_ptr).finish_action();
        }

        if (player_ptr->leaving) {
            break;
        }
    }

    update_smell(*player_ptr->current_floor_ptr, player_ptr->get_position());
}

/*!
 * @brief プレイヤーの行動エネルギーが充填される（＝プレイヤーのターンが回る）毎に行われる処理  / process the effects per 100 energy at player speed.
 */
void process_upkeep_with_speed(PlayerType *player_ptr)
{
    if (player_ptr->enchant_energy_need > 0 && !player_ptr->leaving) {
        player_ptr->enchant_energy_need -= speed_to_energy(player_ptr->pspeed);
    }

    if (player_ptr->enchant_energy_need > 0) {
        return;
    }

    while (player_ptr->enchant_energy_need <= 0) {
        check_music(player_ptr);
        check_demigod(player_ptr);
        SpellHex spell_hex(player_ptr);
        spell_hex.decrease_mana();
        spell_hex.continue_revenge();
        player_ptr->enchant_energy_need += ENERGY_NEED();
    }
}
