/*!
 * @file player-class-specific-data-writer.h
 * @date 2026/12/11
 * @author Habu
 * @brief 職業固有データの書き込み
 */

#pragma once

#include <memory>

struct no_class_specific_data;
struct spell_hex_data_type;
struct smith_data_type;
struct force_trainer_data_type;
class BluemageData;
class MagicEaterDataList;
struct bard_data_type;
struct mane_data_type;
class SniperData;
struct samurai_data_type;
struct monk_data_type;
struct ninja_data_type;
struct dancer_data_type;

class PlayerClassSpecificDataWriter {
public:
    void operator()(const no_class_specific_data &) const {}
    void operator()(const std::shared_ptr<spell_hex_data_type> &spell_hex_data) const;
    void operator()(const std::shared_ptr<smith_data_type> &smith_data) const;
    void operator()(const std::shared_ptr<force_trainer_data_type> &force_trainer_data) const;
    void operator()(const std::shared_ptr<BluemageData> &bluemage_data) const;
    void operator()(const std::shared_ptr<MagicEaterDataList> &magic_eater_data) const;
    void operator()(const std::shared_ptr<bard_data_type> &bird_data) const;
    void operator()(const std::shared_ptr<mane_data_type> &mane_data) const;
    void operator()(const std::shared_ptr<SniperData> &sniper_data) const;
    void operator()(const std::shared_ptr<samurai_data_type> &samurai_data) const;
    void operator()(const std::shared_ptr<monk_data_type> &monk_data) const;
    void operator()(const std::shared_ptr<ninja_data_type> &ninja_data) const;
    void operator()(const std::shared_ptr<dancer_data_type> &dancer_data) const;
};
