#pragma once
/*!
 * @file main-win-macro-key.h
 * @date 2026/12/10
 * @author Hourier
 * @brief マクロにする仮想キーと、修飾があってもマクロにしない仮想キー
 * @details windows.h はここには置かない。仮想キーの一覧は cpp に置く。
 */

#include <array>
#include <cstdint>

//! マクロ用の仮想キー。プロセスに 1 つあり、起動時に load() で表を埋める
class MacroKeyTable {
public:
    MacroKeyTable(const MacroKeyTable &) = delete;
    MacroKeyTable(MacroKeyTable &&) = delete;
    MacroKeyTable &operator=(const MacroKeyTable &) = delete;
    MacroKeyTable &operator=(MacroKeyTable &&) = delete;

    static MacroKeyTable &get_instance();

    void load();
    bool is_special(uint8_t virtual_key) const;
    bool is_ignored(uint8_t virtual_key) const;

private:
    MacroKeyTable() = default;

    static MacroKeyTable instance;

    std::array<bool, 256> special_key_flags{}; //!< 仮想キーごとに、マクロの対象なら true
    std::array<bool, 256> ignored_key_flags{}; //!< 仮想キーごとに、修飾があってもマクロにしないなら true
};
