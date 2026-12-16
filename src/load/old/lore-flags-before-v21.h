/*!
 * @file lore-flags-before-v21.h
 * @brief バージョン21より前のモンスターの思い出フラグを読む
 */

#pragma once

enum class MonraceId : short;
class MonraceDefinition;
class MonraceRecord;

void rd_lore_flags_before_version_21(MonraceDefinition &monrace, MonraceRecord &record, MonraceId monrace_id);
