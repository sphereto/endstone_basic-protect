/// @file record_format.h
/// Plain-text descriptions of log records for lookup and inspect output. Colors are added by the plugin.

#pragma once

#include "logging/log_record.h"
#include "logging/name_table.h"

#include <cstdint>
#include <string>

namespace basic_protect {

/// "45s", "12m", "3.2h" or "5.1d". Negative values (a clock that went backwards) show as "0s".
[[nodiscard]] std::string formatAge(std::int64_t seconds);

/// For example "Steve broke minecraft:stone" or "#tnt exploded minecraft:dirt". Unknown names show as "unknown".
[[nodiscard]] std::string describeRecord(const LogRecord &record, const NameTable &names);

} // namespace basic_protect
