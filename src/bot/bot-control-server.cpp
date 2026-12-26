/*!
 * @file bot-control-server.cpp
 * @brief 外部プログラムからゲームを操作する制御サーバの実装
 * @details
 * 画面内容の読み出しとキー入力の注入を、ループバックTCP上の
 * 1行1JSONのリクエスト/レスポンスとして外部に公開する。
 *
 * フロントエンドの種類には依存しない。画面内容はz-termが全フロントエンド共通で
 * 保持している要求バッファ(term_type::scr)から読み出すため、
 * GUIを表示したまま、人間の操作と併用できる。
 *
 * リクエストを処理するのは、ゲームがキー入力待ちに入った時だけである
 * (term_inkey_wait_hookが呼ばれる時)。これにより、クライアントが観測する画面は
 * 必ず描画が確定した状態のものになる。その代わり、長い処理の最中は応答が待たされる。
 */

#include "bot/bot-control-server.h"
#include "bot/bot-json-output.h"
#include "bot/bot-report.h"
#include "bot/bot-screen.h"
#include "bot/bot-socket-server.h"
#include "bot/bot-subwindow-verifier.h"
#include "game-option/runtime-arguments.h"
#include "io/input-context.h"
#include "io/macro-configurations-store.h"
#include "system/angband-exceptions.h"
#include "system/angband-system.h"
#include "system/angband-version.h"
#include "system/player-type-definition.h"
#include "system/system-variables.h"
#include "term/gameterm.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include "world/world.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <memory>
#include <nlohmann/json.hpp>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tl/expected.hpp>
#include <tl/optional.hpp>
#include <type_traits>
#include <utility>
#include <variant>

namespace {

/*!
 * @brief text_to_ascii()に渡す変換先バッファの大きさ
 * @details
 * text_to_ascii()は変換先をbufsize-1バイトで打ち切ってから終端NULを書き、
 * decode_keys()は出力がbufsize-1に達したものを切り詰められたものとして弾く。
 * そのため受け付けたい最大長より2バイト大きく取らないと、
 * 最大長ちょうどのキー列が入力を全て消費できていても弾かれてしまう。
 * キーキューの大きさが最も大きいx11のメイン端末 (1023) を1リクエストで使い切れるようにする。
 */
constexpr auto BOT_CONTROL_KEYS_BUFFER_SIZE = BOT_CONTROL_MAX_KEYS + 2;
constexpr auto BOT_CONTROL_DEFAULT_MESSAGE_COUNT = 20; //!< messagesリクエストの既定取得件数
constexpr auto BOT_CONTROL_KEYS_BUFFER_FILLER = '\xff'; //!< text_to_ascii()が書いた終端を見分けるための番兵

/*!
 * @brief 1回の入力待ちでソケットを監視する長さ
 * @details
 * この間フロントエンドのイベントは取り出されないため、長くすると手元の操作が鈍る。
 * 逆に短くするとソケットを監視する回数が増える。人間が遅れを感じない範囲で長めに取る。
 */
constexpr auto BOT_CONTROL_POLL_INTERVAL = std::chrono::milliseconds(15);

/*!
 * @brief イベントを持たない端末で1回の入力待ちにソケットを監視する長さ
 * @details
 * 取り出すべきフロントエンドのイベントが無い端末 (term_type::never_events) では、
 * 短い間隔で起き直す必要が無い。期限は待つ長さの上限でしかなく、
 * 接続やデータが届けばselect()は即座に返るため、長く取っても応答は遅くならない。
 * 一方、無制限に待つと接続したまま黙り込んだクライアントを打ち切れなくなる
 * (BotSocketServerのdrop_idle_client()) ため、有限に留める。
 */
constexpr auto BOT_CONTROL_IDLE_POLL_INTERVAL = std::chrono::seconds(1);

std::unique_ptr<BotSocketServer> bot_control_server;

//! フロントエンドが登録した端末の大きさを変える関数 (登録されていなければ大きさを変えられない)
BotTermResizer bot_term_resizer = nullptr;

/*!
 * @brief リクエストの処理結果
 * @details
 * 終了要求をレスポンスのキーで表すと、リクエストの結果として同名のキーが現れた時に
 * 意図せず終了してしまう。レスポンスとは別のフラグで持つことで、両者の取り違えを型で防ぐ。
 */
struct RequestResult {
    RequestResult(nlohmann::json response, bool is_quit_requested = false)
        : response(std::move(response))
        , is_quit_requested(is_quit_requested)
    {
    }

    nlohmann::json response; //!< クライアントへ返すレスポンス
    bool is_quit_requested; //!< ゲームの終了を要求されたか否か
};

/*!
 * @brief エラーを表すレスポンスを生成する
 * @param id リクエストのid (無い場合はnull)
 * @param message エラーの内容
 * @return レスポンスのJSONオブジェクト
 */
nlohmann::json make_error_response(const nlohmann::json &id, std::string_view message)
{
    return {
        { "id", id },
        { "ok", false },
        { "error", std::string(message) },
    };
}

/*!
 * @brief 成功を表すレスポンスを生成する
 * @param id リクエストのid (無い場合はnull)
 * @param result リクエストの結果
 * @return レスポンスのJSONオブジェクト
 * @details
 * 結果はプロトコルのキー(id・ok)と同じ階層へ展開せず、resultの下へ入れ子にする。
 * 展開すると、将来の結果にidやokと同名のキーが生えた時に値が黙って捨てられる。
 */
nlohmann::json make_ok_response(const nlohmann::json &id, nlohmann::json result = nlohmann::json::object())
{
    return {
        { "id", id },
        { "ok", true },
        { "result", std::move(result) },
    };
}

/*!
 * @brief 入力の種類を応答で使う名前へ変換する
 * @param kind 入力の種類
 * @return 応答の input_context.kind に入れる名前
 */
std::string_view input_kind_name(InputKind kind)
{
    switch (kind) {
    case InputKind::CONFIRM:
        return "confirm";
    case InputKind::COMMAND_CHAR:
        return "command_char";
    case InputKind::STRING:
        return "string";
    case InputKind::QUANTITY:
        return "quantity";
    case InputKind::MORE:
        return "more";
    case InputKind::COMMAND:
        return "command";
    case InputKind::ITEM:
        return "item";
    case InputKind::DIRECTION:
        return "direction";
    case InputKind::TARGET:
        return "target";
    case InputKind::POINT:
        return "point";
    case InputKind::ANY_KEY:
        return "any_key";
    case InputKind::SPELL:
        return "spell";
    case InputKind::BUILDING:
        return "building";
    case InputKind::FILE_VIEW:
        return "file";
    case InputKind::BIRTH:
        return "birth";
    case InputKind::BROWSER:
        return "browser";
    case InputKind::OPTION:
        return "option";
    case InputKind::AUTOPICK_EDITOR:
        return "autopick_editor";
    }

    THROW_EXCEPTION(std::logic_error, "Invalid InputKind was specified!");
}

/*!
 * @brief アイテムを選ぶ区分を応答で使う名前へ変換する
 * @param area アイテムを選ぶ区分
 * @return 応答の input_context.area・areas に入れる名前
 */
std::string_view item_selection_area_name(ItemSelectionArea area)
{
    switch (area) {
    case ItemSelectionArea::INVENTORY:
        return "inventory";
    case ItemSelectionArea::EQUIPMENT:
        return "equipment";
    case ItemSelectionArea::FLOOR:
        return "floor";
    }

    THROW_EXCEPTION(std::logic_error, "Invalid ItemSelectionArea was specified!");
}

/*!
 * @brief キャラクター作成の段階を応答で使う名前へ変換する
 * @param step キャラクター作成の段階
 * @return 応答の input_context.step に入れる名前
 */
std::string_view birth_step_name(BirthStep step)
{
    switch (step) {
    case BirthStep::SEX:
        return "sex";
    case BirthStep::RACE:
        return "race";
    case BirthStep::CLASS:
        return "class";
    case BirthStep::FIRST_REALM:
        return "first_realm";
    case BirthStep::SECOND_REALM:
        return "second_realm";
    case BirthStep::ELEMENT_REALM:
        return "element_realm";
    case BirthStep::PERSONALITY:
        return "personality";
    case BirthStep::STAT_LIMITS:
        return "stat_limits";
    case BirthStep::CHARA_LIMITS:
        return "chara_limits";
    case BirthStep::ROLL_RESULT:
        return "roll_result";
    case BirthStep::HISTORY:
        return "history";
    case BirthStep::START:
        return "start";
    }

    THROW_EXCEPTION(std::logic_error, "Invalid BirthStep was specified!");
}

/*!
 * @brief 入力の種類ごとの詳細を、入力の文脈のJSONに足すキーへ変換する
 * @details 詳細の型ごとに関数を分けてstd::visitで呼び分ける。詳細の型を足したときに変換を書き漏らすと、コンパイルが通らない。
 */
class InputDetailsJsonConverter {
public:
    nlohmann::json operator()(std::monostate) const
    {
        return nlohmann::json::object();
    }

    nlohmann::json operator()(const StringInputDetails &details) const
    {
        return { { "max_length", details.max_length }, { "initial", to_json_utf8(details.initial) } };
    }

    nlohmann::json operator()(const QuantityInputDetails &details) const
    {
        return { { "max", details.max }, { "initial", details.initial } };
    }

    nlohmann::json operator()(const CommandInputDetails &details) const
    {
        const auto item_list = details.item_list ? nlohmann::json(item_selection_area_name(*details.item_list)) : nlohmann::json();
        return { { "shopping", details.shopping }, { "item_list", item_list } };
    }

    nlohmann::json operator()(const ItemInputDetails &details) const
    {
        auto areas = nlohmann::json::array();
        if (details.inventory) {
            areas.push_back(item_selection_area_name(ItemSelectionArea::INVENTORY));
        }

        if (details.equipment) {
            areas.push_back(item_selection_area_name(ItemSelectionArea::EQUIPMENT));
        }

        if (details.floor) {
            areas.push_back(item_selection_area_name(ItemSelectionArea::FLOOR));
        }

        return {
            { "area", item_selection_area_name(details.area) },
            { "areas", std::move(areas) },
            { "first_label", std::string(1, details.first_label) },
            { "last_label", std::string(1, details.last_label) },
            { "force", details.force },
            { "menu", details.menu },
        };
    }

    nlohmann::json operator()(const DirectionInputDetails &details) const
    {
        return { { "can_choose_target", details.can_choose_target }, { "has_target", details.has_target }, { "at_feet", details.at_feet } };
    }

    nlohmann::json operator()(const TargetInputDetails &details) const
    {
        return {
            { "look", details.look },
            { "free", details.free_mode },
            { "can_target", details.can_target },
            { "y", details.pos.y },
            { "x", details.pos.x },
        };
    }

    nlohmann::json operator()(const PointInputDetails &details) const
    {
        return { { "y", details.pos.y }, { "x", details.pos.x } };
    }

    nlohmann::json operator()(const SpellInputDetails &details) const
    {
        return {
            { "first_label", std::string(1, details.first_label) },
            { "last_label", std::string(1, details.last_label) },
            { "list", details.list },
            { "browse", details.browse },
            { "menu", details.menu },
        };
    }

    nlohmann::json operator()(const BirthInputDetails &details) const
    {
        return { { "step", birth_step_name(details.step) } };
    }
};

/*!
 * @brief 現在の入力待ちの文脈をJSONへ変換する
 */
nlohmann::json make_input_context_json()
{
    const auto &context = get_input_context();
    if (!context) {
        return nullptr;
    }

    auto result = nlohmann::json{ { "kind", input_kind_name(context->kind) }, { "prompt", to_json_utf8(context->prompt) } };
    result.update(std::visit(InputDetailsJsonConverter(), context->details));
    return result;
}

/*!
 * @brief リクエストから指定した型の値を取り出す
 * @param request リクエストのJSONオブジェクト
 * @param key 取り出す値のキー
 * @param default_value キーが存在しない場合に返す既定値
 * @return 取り出した値。値の型が期待する型と異なる場合や、整数がTに収まらない場合はnullopt
 * @details
 * nlohmann::json::value()は型が異なると例外を投げる。これをそのまま送出すると
 * serve_request()がidを持たないエラーレスポンスに変換してしまい、
 * クライアントがレスポンスをリクエストと対応付けられなくなるため、ここで型を検証する。
 *
 * 整数はget<T>()で変換すると、Tに収まらない値が黙って切り詰められる。例えば4294967376は
 * 32ビットのintでは80になり、範囲外の指定が有効な値として受け付けられてしまうため、
 * 変換する前にTに収まるかを確かめる。
 */
template <typename T>
tl::optional<T> find_request_value(const nlohmann::json &request, const char *key, T default_value)
{
    const auto it = request.find(key);
    if ((it == request.end()) || it->is_null()) {
        return default_value;
    }

    const auto is_expected_type = [&it] {
        if constexpr (std::is_same_v<T, bool>) {
            return it->is_boolean();
        } else if constexpr (std::is_integral_v<T>) {
            if (!it->is_number_integer()) {
                return false;
            }

            // 符号無しの整数として保持された値をint64_tで読むと、大きな値が負の値に化けるため分けて読む
            return it->is_number_unsigned() ? std::in_range<T>(it->template get<uint64_t>()) : std::in_range<T>(it->template get<int64_t>());
        } else {
            return it->is_string();
        }
    }();

    if (!is_expected_type) {
        return tl::nullopt;
    }

    return it->template get<T>();
}

/*!
 * @brief 有効な端末か調べる
 * @param index angband_terms上の添字
 * @return 有効な端末である場合TRUE
 * @details
 * 生成されていない副端末の添字を指定された場合に弾くためのもの。
 * 画面バッファ(term_type::scr)はterm_init()で確保されterm_nuke()で解放されるため、
 * 生成前・破棄後の端末を読ませないようバッファの有無も併せて見る。
 */
bool is_valid_term_index(int index)
{
    if ((index < 0) || std::cmp_greater_equal(index, angband_terms.size())) {
        return false;
    }

    const auto *t = angband_terms[index];
    return (t != nullptr) && (t->scr != nullptr);
}

/*!
 * @brief リクエストから対象の端末の添字を取り出す
 * @param request リクエストのJSONオブジェクト
 * @return 有効な端末の添字 (既定は主端末の0)。取り出せない場合はエラーの理由
 */
tl::expected<int, std::string> find_term_index(const nlohmann::json &request)
{
    const auto index = find_request_value(request, "term", 0);
    if (!index) {
        return tl::make_unexpected("\"term\" must be an integer");
    }

    if (!is_valid_term_index(*index)) {
        return tl::make_unexpected("the term index is out of range");
    }

    return *index;
}

/*!
 * @brief infoリクエストに対する端末情報とビルド情報と、stateのfieldsで選べる項目を生成する
 * @return レスポンスのJSONオブジェクト
 * @details
 * 端末の数と大きさはフロントエンドが決めるため、クライアントは画面を読む前に
 * ここで得た大きさを見ること。80x24とは限らない。
 * 列挙する端末はscreenリクエストと同じ判定で選び、ここに挙げた端末を
 * screenが拒む食い違いが起きないようにする。
 */
nlohmann::json make_info_response()
{
    auto terms = nlohmann::json::array();
    for (const auto &[index, term] : std::views::zip(std::views::iota(0), angband_terms)) {
        if (!is_valid_term_index(index)) {
            continue;
        }

        terms.push_back({
            { "index", index },
            { "width", static_cast<int>(term->wid) },
            { "height", static_cast<int>(term->hgt) },
        });
    }

    return {
        { "protocol_version", BOT_JSON_PROTOCOL_VERSION },
        { "system", std::string(ANGBAND_SYS) },
        { "version", to_json_utf8(AngbandSystem::get_instance().build_version_expression(VersionExpression::FULL)) },
#ifdef JP
        { "japanese", true },
#else
        { "japanese", false },
#endif
        { "terms", terms },
        // state の fields で選べる項目。このキーが無い版の本体は fields を受け付けない
        { "state_fields", make_bot_snapshot_field_names_json() },
    };
}

/*!
 * @brief キー列のマクロ表記がtext_to_ascii()で意図どおりに変換できるか検証する
 * @param keys 検証するキー列
 * @return 変換させてはならない場合はその理由。問題が無い場合はnullopt
 * @details
 * text_to_ascii()は「\x」のように末尾で引数が足りていないエスケープを黙って捨てるため、
 * そのまま渡すとキー列の一部が注入されないまま成功を返してしまう。
 * 同じ歩幅で先に走査し、そのような入力を変換前にエラーとして弾く。
 * 以下の歩幅はio/macro-configurations-store.cppのtext_to_ascii()の分岐と対になっている。
 * 向こうを変更する場合はこちらも併せて見直すこと。
 */
tl::optional<std::string> find_invalid_key_notation(std::string_view keys)
{
    // text_to_ascii()はNULを終端とみなして走査を打ち切るため、
    // そのまま渡すとキー列が黙って切り詰められる
    if (keys.find('\0') != std::string_view::npos) {
        return "the key sequence contains a NUL character";
    }

    constexpr auto incomplete_escape = "the key sequence ends with an incomplete escape";
    for (size_t i = 0; i < keys.length();) {
        const auto ch = keys[i];
        if (ch == '^') {
            // 「^X」はXを1文字消費する
            if (i + 1 >= keys.length()) {
                return incomplete_escape;
            }

            i += 2;
            continue;
        }

        if (ch != '\\') {
            i++;
            continue;
        }

        if (i + 1 >= keys.length()) {
            return incomplete_escape;
        }

        // 「\[～]」はマクロトリガ表記だが、展開結果がフロントエンドのprefファイル (T:行) の定義に依存し、
        // 定義を持たない端末 (GCU版や--headless等) では通常の文字として注入されてしまうため受け付けない
        if (keys[i + 1] == '[') {
            return "the macro trigger notation is not supported";
        }

        // 「\xNN」「\0NN」～「\3NN」は続く2文字を消費する
        const auto has_two_digits = (keys[i + 1] == 'x') || ((keys[i + 1] >= '0') && (keys[i + 1] <= '3'));
        const auto consumed = has_two_digits ? 4 : 2;
        if (i + consumed > keys.length()) {
            return incomplete_escape;
        }

        i += consumed;
    }

    return tl::nullopt;
}

/*!
 * @brief キー列のマクロ表記を解釈する
 * @param keys 解釈するキー列 (「\e」「^X」等のマクロ表記を使用できる)
 * @return 解釈した結果のバイト列。解釈できない場合はエラーの内容
 * @details
 * text_to_ascii() (io/macro-configurations-store.cpp) は書き込んだ長さを返さず
 * NUL終端の文字列を書くだけであるため、変換前にバッファを番兵で埋めておき、
 * 末尾側に残った番兵の直前を終端とみなす。
 * こうすると「^@」等が生成する埋め込みのNULを終端と区別して検出できる。
 */
tl::expected<std::string, std::string> decode_keys(const std::string &keys)
{
    if (const auto invalid = find_invalid_key_notation(keys); invalid) {
        return tl::make_unexpected(*invalid);
    }

    std::array<char, BOT_CONTROL_KEYS_BUFFER_SIZE> buffer;
    buffer.fill(BOT_CONTROL_KEYS_BUFFER_FILLER);
    text_to_ascii(buffer.data(), keys, buffer.size());

    const auto terminator = std::find_if(buffer.rbegin(), buffer.rend(), [](char ch) { return ch != BOT_CONTROL_KEYS_BUFFER_FILLER; });
    if (terminator == buffer.rend()) {
        // 番兵が1つも上書きされていない場合。text_to_ascii()は必ず終端NULを書くため
        // 現在の実装では起こらないが、長さが負値になる経路を残さないよう弾いておく
        return tl::make_unexpected("failed to decode the key sequence");
    }

    std::string decoded(buffer.data(), std::distance(terminator, buffer.rend()) - 1);

    // text_to_ascii()は変換先が尽きると無言で打ち切るため、出力が上限に達していれば
    // 切り詰められたものとして扱う。一部だけ注入された状態で成功を返すと、
    // キー列の再生結果が黙って食い違ってしまう
    if (decoded.size() + 1 >= buffer.size()) {
        return tl::make_unexpected("the key sequence is too long");
    }

    // term_key_push()はNULを積めないため、黙って取りこぼすのではなくエラーとする
    if (decoded.find('\0') != std::string::npos) {
        return tl::make_unexpected("the key sequence contains a NUL character");
    }

    return decoded;
}

/*!
 * @brief キー列を解釈して現在の端末のキューへ注入する
 * @param keys 注入するキー列 (「\e」「^X」等のマクロ表記を使用できる)
 * @return キューへ積んだキーの数。積めなかった場合はエラーの内容
 */
tl::expected<int, std::string> push_keys(const std::string &keys)
{
    const auto decoded = decode_keys(keys);
    if (!decoded) {
        return tl::make_unexpected(decoded.error());
    }

    if (term_keys_push(*decoded) != 0) {
        return tl::make_unexpected("the key queue does not have enough room");
    }

    return static_cast<int>(decoded->size());
}

/*!
 * @brief screenリクエストを処理する
 * @param id リクエストのid
 * @param request リクエストのJSONオブジェクト
 * @return レスポンスのJSONオブジェクト
 */
nlohmann::json handle_screen_request(const nlohmann::json &id, const nlohmann::json &request)
{
    const auto index = find_term_index(request);
    if (!index) {
        return make_error_response(id, index.error());
    }

    const auto with_attrs = find_request_value(request, "attrs", true);
    if (!with_attrs) {
        return make_error_response(id, "\"attrs\" must be a boolean");
    }

    auto screen = make_bot_screen_json(*angband_terms[*index], *with_attrs);
    screen["term"] = *index;
    screen["input_context"] = make_input_context_json();
    return make_ok_response(id, std::move(screen));
}

/*!
 * @brief resizeリクエストを処理する
 * @param id リクエストのid
 * @param request リクエストのJSONオブジェクト
 * @return レスポンスのJSONオブジェクト
 * @details
 * 大きさを変える手段はフロントエンドが登録する (set_bot_term_resizer())。
 * 大きさの範囲の判定と、範囲外の場合の理由はフロントエンド側が受け持つ。
 */
nlohmann::json handle_resize_request(const nlohmann::json &id, const nlohmann::json &request)
{
    if (bot_term_resizer == nullptr) {
        return make_error_response(id, "resizing a terminal is not supported by this frontend");
    }

    const auto index = find_term_index(request);
    if (!index) {
        return make_error_response(id, index.error());
    }

    // 大きさに既定値は無い。キーが無い場合は0として扱い、範囲外として理由を返させる
    const auto width = find_request_value(request, "width", 0);
    const auto height = find_request_value(request, "height", 0);
    if (!width || !height) {
        return make_error_response(id, "\"width\" and \"height\" must be integers");
    }

    if (const auto resized = bot_term_resizer(*index, { *width, *height }); !resized) {
        return make_error_response(id, resized.error());
    }

    return make_ok_response(id, { { "term", *index }, { "width", *width }, { "height", *height } });
}

/*!
 * @brief stateリクエストを処理する
 * @param id リクエストのid
 * @param request リクエストのJSONオブジェクト
 * @return レスポンスのJSONオブジェクト
 * @details
 * キャラクターが生成される前は内部状態を構築できないためエラーを返す。
 * grid_mapはフロア全域を走査して生成し、出力量は既知の地形に依存する。
 * 地図が要らないクライアントは生成・転送を省略できる。
 * fields で最上位の項目を選ぶと、選ばなかった項目は生成しない。
 */
nlohmann::json handle_state_request(const nlohmann::json &id, const nlohmann::json &request)
{
    const auto is_ready = AngbandWorld::get_instance().character_generated && (p_ptr != nullptr) && (p_ptr->current_floor_ptr != nullptr);
    if (!is_ready) {
        return make_error_response(id, "the game state is not ready yet");
    }

    const auto include_map = find_request_value(request, "map", true);
    if (!include_map) {
        return make_error_response(id, "\"map\" must be a boolean");
    }

    // fields が無いときは null と同じく扱い、すべての項目にするかどうかは parse_bot_snapshot_fields() だけで決める
    const auto fields = parse_bot_snapshot_fields(request.value("fields", nlohmann::json()));
    if (!fields) {
        return make_error_response(id, fields.error());
    }

    auto state = make_bot_json_snapshot(p_ptr, *include_map, *fields);
    state["input_context"] = make_input_context_json();
    return make_ok_response(id, std::move(state));
}

/*!
 * @brief verify_subwindowsリクエストを処理する
 * @param id リクエストのid
 * @return レスポンスのJSONオブジェクト
 * @details
 * サブウィンドウの描き直しの漏れを調べる (verify_bot_subwindows())。
 * 調べるために全てのサブウィンドウを描き直すので、検証のためだけに使う。
 * 描き直すサブウィンドウ (全体図など) はフロアを要するため、ダンジョン (町を含む) に入る前はエラーを返す。
 * コマンドの入力待ち (入力の文脈が COMMAND) でなければエラーを返す。コマンドの途中の入力待ち (ターゲットの選択や
 * 「見る」など) では、サブウィンドウがカーソルの位置などに合わせた内容を描いていることがあり、
 * 描き直すと食い違いが出たうえに表示も変わってしまうため。
 * 持ち物・装備品の一覧の後の待ちも、文脈は COMMAND だが i・e のコマンドの途中なのでエラーを返す。
 */
nlohmann::json handle_verify_subwindows_request(const nlohmann::json &id)
{
    const auto &world = AngbandWorld::get_instance();
    const auto is_ready = world.character_dungeon && (p_ptr != nullptr) && (p_ptr->current_floor_ptr != nullptr);
    if (!is_ready) {
        return make_error_response(id, "the game is not in a dungeon yet");
    }

    // 入力の文脈は入れ子の入力待ち (-続く- など) で上書きされるので、コマンドの入力そのものを待っているときだけ COMMAND になる
    const auto &context = get_input_context();
    if (!context || (context->kind != InputKind::COMMAND)) {
        return make_error_response(id, "the game is not waiting for a command");
    }

    // 持ち物・装備品の一覧の後の待ちは i・e のコマンドの途中で、メッセージの色などコマンドの区切りで変わる表示がまだ描き直されていない
    const auto *details = std::get_if<CommandInputDetails>(&context->details);
    if ((details != nullptr) && details->item_list) {
        return make_error_response(id, "the game is showing the inventory or equipment list");
    }

    return make_ok_response(id, verify_bot_subwindows(p_ptr));
}

/*!
 * @brief リクエストのJSONオブジェクトを解釈して処理する
 * @param request リクエストのJSONオブジェクト
 * @return リクエストの処理結果
 */
RequestResult dispatch_request(const nlohmann::json &request)
{
    if (!request.is_object()) {
        return make_error_response(nullptr, "the request must be a JSON object");
    }

    const auto id = request.value("id", nlohmann::json());
    const auto op = find_request_value(request, "op", std::string());
    if (!op) {
        return make_error_response(id, "\"op\" must be a string");
    }

    if (*op == "info") {
        return make_ok_response(id, make_info_response());
    }

    if (*op == "screen") {
        return handle_screen_request(id, request);
    }

    if (*op == "keys") {
        // screenと異なりtermを取らないのは、キーを消費するのが常に現在の端末(game_term)であるため。
        // 副端末のキューへ積んでもゲームには届かない
        const auto keys = find_request_value(request, "keys", std::string());
        if (!keys) {
            return make_error_response(id, "\"keys\" must be a string");
        }

        if (keys->empty()) {
            return make_error_response(id, "\"keys\" must be a non-empty string");
        }

        const auto pushed = push_keys(*keys);
        if (!pushed) {
            return make_error_response(id, pushed.error());
        }

        return make_ok_response(id, { { "pushed", *pushed } });
    }

    if (*op == "resize") {
        return handle_resize_request(id, request);
    }

    if (*op == "state") {
        return handle_state_request(id, request);
    }

    if (*op == "messages") {
        const auto count = find_request_value(request, "count", BOT_CONTROL_DEFAULT_MESSAGE_COUNT);
        if (!count) {
            return make_error_response(id, "\"count\" must be an integer");
        }

        return make_ok_response(id, { { "messages", make_message_history_json(*count) } });
    }

    if (*op == "verify_subwindows") {
        return handle_verify_subwindows_request(id);
    }

    if (*op == "quit") {
        // quit()はセーブせずにプロセスを終えるため、進行中のゲームを残したい場合は
        // クライアントが「セーブして終了」のキー(^X)とその確認のESCをkeysで送ること
        // (詳細はtools/bot/README.mdを参照)
        return RequestResult(make_ok_response(id, { { "quitting", true } }), true);
    }

    return make_error_response(id, "unknown op: " + *op);
}

/*!
 * @brief 接続済みのクライアントからリクエストを1件受信して処理する
 * @param deadline 受信と送信の待機に用いる期限
 * @details
 * クライアントが切断された場合と、期限内に1行が揃わなかった場合は何もせずに戻る。
 * 受信の途中経過はサーバが保持しているため、続きは次の入力待ちで組み立てられる。
 * 不正なJSONや内部状態の構築失敗でゲームを巻き込んで落とさないよう、
 * 例外は全てここで捕捉してエラーレスポンスに変換する。
 * 終了するか否かはレスポンスの内容ではなくRequestResultのフラグで判断する。
 */
void serve_request(const SocketWaitDeadline &deadline)
{
    const auto line = bot_control_server->receive_line(deadline);
    if (!line) {
        return;
    }

    RequestResult result{ nlohmann::json() };
    try {
        result = dispatch_request(nlohmann::json::parse(*line));
    } catch (const std::exception &e) {
        result = make_error_response(nullptr, e.what());
    }

    // 期限内に送り切れなかった分はサーバが保持し、次の入力待ちで続きを送る
    (void)bot_control_server->send_line(result.response.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), deadline);

    // レスポンスが届いたか否かに関わらず終了する。送信の失敗で終了要求を握り潰すと、
    // クライアントが去った後もプロセスが残る
    if (result.is_quit_requested) {
        bot_control_server->flush_response_until_timeout();
        quit("");
    }
}

/*!
 * @brief キー入力待ちの間に呼ばれ、届いているリクエストを処理する
 * @details
 * ゲームの進行を止めないよう、接続・受信・送信の全てを短い期限で打ち切って必ず戻る。
 * 何も届いていなければ何もしない。呼び出し側のterm_inkey()が
 * フロントエンドのイベント処理と本関数を交互に繰り返す。
 * 期限内に処理し切れなかった受信と送信はサーバが途中の状態を保持しており、
 * 次の呼び出しで続きから再開する。
 */
void serve_pending_requests()
{
    if (!bot_control_server) {
        // サーバが失われた後はフロントエンド本来のブロッキング待機に戻す
        term_inkey_wait_hook = nullptr;
        return;
    }

    // 接続・受信・送信で期限を共有し、1回の入力待ちで止まる時間が監視の長さを超えないようにする。
    // 待たせている端末がイベントを持たないなら、取り出すために起き直す必要が無いので長く待つ
    const auto deadline = make_deadline(game_term->never_events ? BOT_CONTROL_IDLE_POLL_INTERVAL : BOT_CONTROL_POLL_INTERVAL);

    // 送り切れていないレスポンスがあれば、次のリクエストを受ける前に送り切る
    if (!bot_control_server->flush_response(deadline)) {
        return;
    }

    if (!bot_control_server->accept_client(deadline)) {
        return;
    }

    if (!bot_control_server->wait_readable(deadline)) {
        return;
    }

    serve_request(deadline);
}

}

/*!
 * @brief 制御サーバから端末の大きさを変える関数を登録する
 * @param resizer 端末の大きさを変える関数
 * @details
 * 実際のウィンドウを持つフロントエンドでは、ゲームの端末だけ大きさを変えるとウィンドウと
 * 食い違ってしまう。そのため、ウィンドウの大きさを合わせられるフロントエンドだけが登録する。
 * 制御サーバの起動とは独立しており、起動の前後どちらで登録してもよい。
 */
void set_bot_term_resizer(BotTermResizer resizer)
{
    bot_term_resizer = resizer;
}

/*!
 * @brief 制御サーバを起動する
 * @details
 * --control-portが指定されていない場合は何もしない。
 * 待ち受けを開始するだけでクライアントの接続は待たないため、ゲームの開始は妨げない。
 * 明示的に指定されたポートで待ち受けられないまま起動しても意図した操作ができないため、
 * 失敗した場合は理由を通知して終了する。
 */
void init_bot_control_server()
{
    if (!arg_control_port) {
        return;
    }

    prepare_bot_report();
    auto server = std::make_unique<BotSocketServer>(*arg_control_port);
    if (!server->listen_on_loopback()) {
        quit("Unable to start the game control server!");
    }

    bot_control_server = std::move(server);
    term_inkey_wait_hook = serve_pending_requests;
}

/*!
 * @brief 制御サーバを停止する
 * @details 停止後の入力待ちはフロントエンド本来のものに戻る。
 */
void shutdown_bot_control_server()
{
    term_inkey_wait_hook = nullptr;
    bot_control_server.reset();
}
