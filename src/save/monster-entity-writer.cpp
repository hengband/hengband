#include "save/monster-entity-writer.h"
#include "load/old/monster-flag-types-savefile50.h"
#include "save/save-util.h"
#include "system/monster-entity.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-converter.h"

MonsterEntityWriter::MonsterEntityWriter(const MonsterEntity &monster)
    : monster(monster)
{
}

/*!
 * @brief モンスター情報をセーブデータに書き込む
 */
void MonsterEntityWriter::write_to_savedata() const
{
    const auto flags = this->write_monster_flags();

    wr_s16b(enum2i(this->monster.r_idx));
    wr_byte((byte)this->monster.fy);
    wr_byte((byte)this->monster.fx);
    wr_s16b((int16_t)this->monster.hp);
    wr_s16b((int16_t)this->monster.maxhp);
    wr_s16b((int16_t)this->monster.max_maxhp);
    wr_u32b(this->monster.dealt_damage);

    if (any_bits(flags, SaveDataMonsterFlagType::AP_R_IDX)) {
        wr_s16b(enum2i(this->monster.ap_r_idx));
    }

    if (any_bits(flags, SaveDataMonsterFlagType::SUB_ALIGN)) {
        wr_byte(this->monster.sub_align);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::SLEEP)) {
        wr_s16b(this->monster.get_timed_effect(MonsterTimedEffect::SLEEP));
    }

    wr_byte((byte)this->monster.mspeed);
    wr_s16b(this->monster.energy_need);
    this->write_monster_info(flags);
}

uint32_t MonsterEntityWriter::write_monster_flags() const
{
    uint32_t flags = 0x00000000;
    if (!this->monster.is_original_ap()) {
        set_bits(flags, SaveDataMonsterFlagType::AP_R_IDX);
    }

    if (this->monster.sub_align) {
        set_bits(flags, SaveDataMonsterFlagType::SUB_ALIGN);
    }

    if (this->monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
        set_bits(flags, SaveDataMonsterFlagType::SLEEP);
    }

    if (this->monster.has_timed_effect(MonsterTimedEffect::FAST)) {
        set_bits(flags, SaveDataMonsterFlagType::FAST);
    }

    if (this->monster.has_timed_effect(MonsterTimedEffect::SLOW)) {
        set_bits(flags, SaveDataMonsterFlagType::SLOW);
    }

    if (this->monster.has_timed_effect(MonsterTimedEffect::STUN)) {
        set_bits(flags, SaveDataMonsterFlagType::STUNNED);
    }

    if (this->monster.has_timed_effect(MonsterTimedEffect::CONFUSION)) {
        set_bits(flags, SaveDataMonsterFlagType::CONFUSED);
    }

    if (this->monster.has_timed_effect(MonsterTimedEffect::FEAR)) {
        set_bits(flags, SaveDataMonsterFlagType::MONFEAR);
    }

    if (this->monster.target_y) {
        set_bits(flags, SaveDataMonsterFlagType::TARGET_Y);
    }

    if (this->monster.target_x) {
        set_bits(flags, SaveDataMonsterFlagType::TARGET_X);
    }

    if (this->monster.has_timed_effect(MonsterTimedEffect::INVULNERABILITY)) {
        set_bits(flags, SaveDataMonsterFlagType::INVULNER);
    }

    if (this->monster.smart.any()) {
        set_bits(flags, SaveDataMonsterFlagType::SMART);
    }

    if (this->monster.exp) {
        set_bits(flags, SaveDataMonsterFlagType::EXP);
    }

    if (this->monster.mflag2.any()) {
        set_bits(flags, SaveDataMonsterFlagType::MFLAG2);
    }

    if (this->monster.is_named()) {
        set_bits(flags, SaveDataMonsterFlagType::NICKNAME);
    }

    if (this->monster.has_parent()) {
        set_bits(flags, SaveDataMonsterFlagType::PARENT);
    }

    if (this->monster.mflag.any()) {
        set_bits(flags, SaveDataMonsterFlagType::MFLAG);
    }

    if (this->monster.ml) {
        set_bits(flags, SaveDataMonsterFlagType::VISIBLE);
    }

    wr_u32b(flags);
    return flags;
}

void MonsterEntityWriter::write_monster_info(uint32_t flags) const
{
    byte tmp8u;
    if (any_bits(flags, SaveDataMonsterFlagType::FAST)) {
        tmp8u = (byte)this->monster.get_timed_effect(MonsterTimedEffect::FAST);
        wr_byte(tmp8u);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::SLOW)) {
        tmp8u = (byte)this->monster.get_timed_effect(MonsterTimedEffect::SLOW);
        wr_byte(tmp8u);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::STUNNED)) {
        tmp8u = (byte)this->monster.get_timed_effect(MonsterTimedEffect::STUN);
        wr_byte(tmp8u);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::CONFUSED)) {
        tmp8u = (byte)this->monster.get_timed_effect(MonsterTimedEffect::CONFUSION);
        wr_byte(tmp8u);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::MONFEAR)) {
        tmp8u = (byte)this->monster.get_timed_effect(MonsterTimedEffect::FEAR);
        wr_byte(tmp8u);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::TARGET_Y)) {
        wr_s16b((int16_t)this->monster.target_y);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::TARGET_X)) {
        wr_s16b((int16_t)this->monster.target_x);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::INVULNER)) {
        tmp8u = (byte)this->monster.get_timed_effect(MonsterTimedEffect::INVULNERABILITY);
        wr_byte(tmp8u);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::SMART)) {
        wr_FlagGroup(this->monster.smart, wr_byte);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::EXP)) {
        wr_u32b(this->monster.exp);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::MFLAG2)) {
        wr_FlagGroup(this->monster.mflag2, wr_byte);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::NICKNAME)) {
        wr_string(this->monster.nickname);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::PARENT)) {
        wr_s16b(this->monster.parent_m_idx);
    }

    if (any_bits(flags, SaveDataMonsterFlagType::MFLAG)) {
        wr_FlagGroup(this->monster.mflag, wr_byte);
    }
}
