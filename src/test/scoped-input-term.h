/*!
 * @file scoped-input-term.h
 * @brief 入力を待つ処理のテストのために、メモリ上の端末とプレイヤーを用意する
 */

#pragma once

#include "cmd-io/macro-util.h"
#include "effect/spells-effect-util.h"
#include "game-option/cheat-options.h"
#include "game-option/input-options.h"
#include "game-option/map-screen-options.h"
#include "game-option/text-display-options.h"
#include "io/command-repeater.h"
#include "io/input-context.h"
#include "io/input-key-acceptor.h"
#include "io/input-key-requester.h"
#include "io/macro-configurations-store.h"
#include "io/signal-handlers.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "target/target.h"
#include "term/gameterm.h"
#include "term/z-term.h"
#include "test/scoped-redrawing-flags.h"
#include "test/scoped-restore.h"
#include "util/finalizer.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <doctest/doctest.h>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace test {

/*!
 * @brief 入力の処理が触るグローバル変数を覚えておき、スコープを抜けるときに元へ戻す
 */
[[nodiscard]] inline auto scoped_restore_input_globals()
{
    return test::scoped_restore(p_ptr, angband_terms, game_term, term_inkey_wait_hook, msg_flag, num_more, command_arg, command_cmd, command_new,
        command_dir, command_see, command_wrk, command_gap, use_menu, project_length, inkey_base, inkey_xtra, inkey_scan, inkey_flag, inkey_next, signal_count);
}

/*!
 * @brief 入力の処理が参照するオプション・キーマップ・マクロを覚えておき、スコープを抜けるときに元へ戻す
 */
[[nodiscard]] inline auto scoped_restore_input_options()
{
    return test::scoped_restore(auto_more, skip_more, quick_messages, command_menu, rogue_like_commands, always_repeat, cheat_turn, fresh_once, fresh_message,
        hilite_player, always_show_list, carry_query_flag, easy_floor, use_old_target, keymap_actions_map, macro_patterns, macro_actions, active_macros);
}

/*!
 * @brief 方向の入力が参照する、最後に選んだターゲットを覚えておき、スコープを抜けるときに元へ戻す
 */
[[nodiscard]] inline auto scoped_restore_last_target()
{
    return util::make_finalizer([target = Target::get_last_target()] { Target::set_last_target(target); });
}

/*!
 * @brief 入力の処理が参照・変更するゲームの進行の状態 (AngbandWorld) を覚えておき、スコープを抜けるときに元へ戻す
 */
[[nodiscard]] inline auto scoped_restore_world_state()
{
    auto &world = AngbandWorld::get_instance();
    return test::scoped_restore(world.timewalk_m_idx, world.character_generated, world.character_dungeon, world.character_saved, world.character_icky_depth);
}

/*!
 * @brief メモリ上の端末とプレイヤーを用意し、入力を待つたびに文脈を確かめてキーを渡す
 * @details 端末がキー入力を待つと、expect() (と then_expect()) で指定した文脈が公開されているかを確かめ、
 *          指定したキーを 1 つずつ渡す。キーを使い切った後にさらに待つと例外を投げてテストを失敗させるので、
 *          入力を待たないことは、expect() を呼ばずに処理を呼ぶことで確かめられる。
 *          スコープを抜けるときに、キーをすべて渡したことと、入力待ちの文脈が残っていないことを確かめる。
 *          入力の処理が触るグローバル変数と更新フラグは、スコープを抜けるときに元へ戻す。
 *          同時に使えるのは 1 つだけで、テストケースごとに作ること。
 */
class ScopedInputTerm {
public:
    /*!
     * @brief 端末とプレイヤーを用意して、ゲームの端末として登録する
     */
    ScopedInputTerm()
    {
        REQUIRE_EQ(current, nullptr);
        REQUIRE_UNARY_FALSE(get_input_context());
        p_ptr = this->player_.get();
        term_init(&this->term, 80, 24, 64);
        static const auto event_operations = std::make_shared<EventOperations>();
        this->term.frontend = event_operations;
        this->term.never_bored = true;
        this->term.never_fresh = true;
        angband_terms.fill(nullptr);
        angband_terms[0] = &this->term;
        term_activate(&this->term);
        term_inkey_wait_hook = nullptr;

        msg_flag = false;
        num_more = 0;
        command_arg = 0;
        command_new = 0;
        command_dir = Direction::none();
        command_see = 0;
        command_wrk = 0;
        use_menu = false;
        project_length = 0;
        inkey_base = false;
        inkey_xtra = false;
        inkey_scan = false;
        inkey_flag = false;
        inkey_next = nullptr;
        signal_count = 0;
        auto_more = false;
        skip_more = false;
        quick_messages = true;
        command_menu = false;
        rogue_like_commands = false;
        always_repeat = false;
        cheat_turn = false;
        fresh_once = false;
        fresh_message = false;
        hilite_player = false;
        always_show_list = false;
        carry_query_flag = false;
        easy_floor = false;
        use_old_target = false;
        Target::clear_last_target();
        keymap_actions_map[KeymapMode::ORIGINAL].assign(256, tl::nullopt);
        keymap_actions_map[KeymapMode::ROGUE].assign(256, tl::nullopt);
        macro_patterns.clear();
        macro_actions.clear();
        active_macros = 0;
        auto &world = AngbandWorld::get_instance();
        world.timewalk_m_idx = 0;
        world.character_generated = false;
        world.character_dungeon = false;
        world.character_saved = false;
        world.character_icky_depth = 0;

        // 数量の入力が前のコマンドの繰り返しと取り違えないよう、繰り返しの記録を '.' だけにする
        command_cmd = '.';
        repeat_check();
        current = this;
    }

    // doctest の --abort-after を指定すると CHECK が例外を投げることがあるので、noexcept にしない
    ~ScopedInputTerm() noexcept(false)
    {
        current = nullptr;

        // テストが失敗して例外で抜けるときは、残ったキーや文脈で失敗を重ねて報告しない
        if (std::uncaught_exceptions() == 0) {
            CHECK_UNARY(this->consumed_all_keys());
            CHECK_UNARY_FALSE(get_input_context());
        }
    }

    ScopedInputTerm(const ScopedInputTerm &) = delete;
    ScopedInputTerm &operator=(const ScopedInputTerm &) = delete;
    ScopedInputTerm(ScopedInputTerm &&) = delete;
    ScopedInputTerm &operator=(ScopedInputTerm &&) = delete;

    /*!
     * @brief 入力の処理に渡すプレイヤー
     */
    PlayerType &player()
    {
        return *this->player_;
    }

    /*!
     * @brief 次に待つ入力の文脈と、待つたびに渡すキーを指定する
     * @param context 待つたびに公開されているはずの文脈
     * @param keys 待つたびに 1 つずつ渡すキー
     * @details 前の expect() で指定したキーが残っていれば、テストを失敗させる。
     */
    void expect(const InputContext &context, std::string_view keys)
    {
        CHECK_UNARY(this->consumed_all_keys());
        this->steps.clear();
        this->step_index = 0;
        this->then_expect(context, keys);
    }

    /*!
     * @brief expect() で指定したキーを渡した後に待つ入力の文脈と、待つたびに渡すキーを足す
     * @param context 待つたびに公開されているはずの文脈
     * @param keys 待つたびに 1 つずつ渡すキー
     * @details 1 つの処理の中で、キーに応じて文脈が変わる入力待ち (アイテムの選択で区分を切り替えるなど) を確かめるときに使う。
     */
    void then_expect(const InputContext &context, std::string_view keys)
    {
        // キーが空だと、文脈を確かめる機会が無いまま通ってしまう
        REQUIRE_UNARY_FALSE(keys.empty());
        for (const auto key : keys) {
            this->steps.emplace_back(context, key);
        }
    }

private:
    inline static ScopedInputTerm *current = nullptr; //!< 端末のフックから参照する、使用中のインスタンス

    // 端末を破棄する前にグローバル変数を戻すよう、端末より後に宣言する。
    // PlayerType は大きいので、スタックではなくヒープに置く。
    std::unique_ptr<PlayerType> player_ = std::make_unique<PlayerType>();
    term_type term;
    decltype(scoped_restore_input_globals()) restore_globals = scoped_restore_input_globals();
    decltype(scoped_restore_input_options()) restore_options = scoped_restore_input_options();
    decltype(scoped_restore_world_state()) restore_world = scoped_restore_world_state();
    decltype(scoped_restore_last_target()) restore_last_target = scoped_restore_last_target();
    decltype(scoped_restore_redrawing_flags<MainWindowRedrawingFlag>()) restore_main_flags = scoped_restore_redrawing_flags<MainWindowRedrawingFlag>();
    decltype(scoped_restore_redrawing_flags<SubWindowRedrawingFlag>()) restore_sub_flags = scoped_restore_redrawing_flags<SubWindowRedrawingFlag>();
    decltype(scoped_restore_redrawing_flags<StatusRecalculatingFlag>()) restore_status_flags = scoped_restore_redrawing_flags<StatusRecalculatingFlag>();
    decltype(scoped_restore_redrawing_flags<InventoryArrangementFlag>()) restore_arrangement_flags = scoped_restore_redrawing_flags<InventoryArrangementFlag>();
    std::vector<std::pair<InputContext, char>> steps; //!< 入力を待つたびに確かめる文脈と、渡すキー
    size_t step_index = 0;

    /*!
     * @brief expect() で指定したキーをすべて渡したか
     */
    bool consumed_all_keys() const
    {
        return this->step_index == this->steps.size();
    }

    /*!
     * @brief 端末が入力を待つたびに呼ばれ、公開されている文脈を確かめてキーを 1 つ渡す
     * @details 待たずにイベントを取り出すだけの呼び出し (value が 0) では、取り出すイベントが無いことを示す 1 を返す。
     */
    class EventOperations : public TerminalFrontendNoOperation {
    public:
        int request(TerminalRequest tr, int value) override
        {
            return event_hook(tr, value);
        }
    };

    static int event_hook(TerminalRequest tr, int value)
    {
        if (tr != TerminalRequest::EVENT) {
            return 0;
        }

        if (value == 0) {
            return 1;
        }

        // 登録した端末はインスタンスと一緒に破棄するので通常は通らないが、使い方を誤ったときに待ち続けないよう例外にする
        if (current == nullptr) {
            throw std::runtime_error("Input wait without ScopedInputTerm");
        }

        if (current->consumed_all_keys()) {
            throw std::runtime_error("Unexpected extra input wait");
        }

        const auto &[context, key] = current->steps[current->step_index++];
        check_context(context);
        REQUIRE_EQ(term_key_push(key), 0);
        return 0;
    }

    /*!
     * @brief 公開されている文脈が指定したものと一致するかを確かめる
     * @param expected 公開されているはずの文脈
     */
    static void check_context(const InputContext &expected)
    {
        const auto &context = get_input_context();
        REQUIRE_UNARY(context.has_value());
        CHECK_EQ(context->kind, expected.kind);
        CHECK_EQ(context->prompt, expected.prompt);
        CHECK_EQ(context->details, expected.details);
    }
};

}
