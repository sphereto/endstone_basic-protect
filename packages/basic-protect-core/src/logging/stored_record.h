/// @file stored_record.h
/// A log record as read back from the database, with its row id and rolled-back flag.

#pragma once

#include "logging/log_record.h"

#include <cstdint>

namespace basic_protect {

struct StoredRecord {
    std::int64_t id = 0;
    LogRecord record;
    bool rolled_back = false;
};

} // namespace basic_protect
