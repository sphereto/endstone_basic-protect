#include "rollback/rollback_plan.h"
#include "test_framework.h"

using basic_protect::BlockChange;
using basic_protect::Dimension;
using basic_protect::LogAction;
using basic_protect::RollbackMode;
using basic_protect::StoredRecord;

namespace {

constexpr std::uint32_t kAir = 0;
constexpr std::uint32_t kStone = 1;
constexpr std::uint32_t kDirt = 2;

StoredRecord stored(std::int64_t id, LogAction action, std::int32_t x, std::int32_t y, std::int32_t z,
                    std::uint32_t old_type, std::uint32_t new_type, Dimension dimension = Dimension::Overworld)
{
    StoredRecord made;
    made.id = id;
    made.record.action = action;
    made.record.x = x;
    made.record.y = y;
    made.record.z = z;
    made.record.old_type = old_type;
    made.record.new_type = new_type;
    made.record.dimension = dimension;
    return made;
}

} // namespace

TEST(rollbackEndsWithTheStateBeforeTheOldestRecord)
{
    // Oldest to newest at one block: place stone, break stone, place dirt. A rollback gets them newest first.
    const std::vector<StoredRecord> newest_first{
        stored(3, LogAction::BlockPlace, 5, 64, 5, kAir, kDirt),
        stored(2, LogAction::BlockBreak, 5, 64, 5, kStone, kAir),
        stored(1, LogAction::BlockPlace, 5, 64, 5, kAir, kStone),
    };
    const auto plan = basic_protect::planRollback(newest_first, RollbackMode::Rollback);
    CHECK_EQ(plan.changes.size(), std::size_t{1});
    CHECK_EQ(plan.changes[0].type, kAir); // the block was air before anything happened
    CHECK_EQ(plan.changes[0].record_count, 3u);
    CHECK_EQ(plan.record_ids.size(), std::size_t{3});
}

TEST(restoreEndsWithTheStateTheNewestRecordLeft)
{
    const std::vector<StoredRecord> oldest_first{
        stored(1, LogAction::BlockPlace, 5, 64, 5, kAir, kStone),
        stored(2, LogAction::BlockBreak, 5, 64, 5, kStone, kAir),
        stored(3, LogAction::BlockPlace, 5, 64, 5, kAir, kDirt),
    };
    const auto plan = basic_protect::planRollback(oldest_first, RollbackMode::Restore);
    CHECK_EQ(plan.changes.size(), std::size_t{1});
    CHECK_EQ(plan.changes[0].type, kDirt);
}

TEST(statesTravelWithTheType)
{
    StoredRecord record = stored(1, LogAction::BlockBreak, 0, 0, 0, kStone, kAir);
    record.record.old_state = 77;
    record.record.new_state = 88;
    CHECK_EQ(basic_protect::planRollback({record}, RollbackMode::Rollback).changes[0].state, 77u);
    CHECK_EQ(basic_protect::planRollback({record}, RollbackMode::Restore).changes[0].state, 88u);
}

TEST(differentBlocksGetTheirOwnChanges)
{
    const std::vector<StoredRecord> records{
        stored(1, LogAction::BlockBreak, 1, 64, 1, kStone, kAir),
        stored(2, LogAction::BlockBreak, 2, 64, 1, kDirt, kAir),
        stored(3, LogAction::BlockBreak, 1, 65, 1, kStone, kAir),
        stored(4, LogAction::BlockBreak, 1, 64, 1, kStone, kAir, Dimension::Nether), // same x,y,z, other dimension
    };
    const auto plan = basic_protect::planRollback(records, RollbackMode::Rollback);
    CHECK_EQ(plan.changes.size(), std::size_t{4});
}

TEST(everyRecordIdIsListedExactlyOnceInItsGroup)
{
    const std::vector<StoredRecord> records{
        stored(10, LogAction::BlockBreak, 1, 64, 1, kStone, kAir),
        stored(11, LogAction::BlockBreak, 2, 64, 1, kDirt, kAir),
        stored(12, LogAction::BlockPlace, 1, 64, 1, kAir, kStone),
    };
    const auto plan = basic_protect::planRollback(records, RollbackMode::Rollback);
    CHECK_EQ(plan.record_ids.size(), std::size_t{3});
    std::size_t covered = 0;
    for (const BlockChange &change : plan.changes) {
        CHECK(change.first_record + change.record_count <= plan.record_ids.size());
        covered += change.record_count;
    }
    CHECK_EQ(covered, std::size_t{3});
    // The two records at (1,64,1) are in one group, in the order they came in (10 before 12).
    for (const BlockChange &change : plan.changes) {
        if (change.record_count == 2) {
            CHECK_EQ(plan.record_ids[change.first_record], std::int64_t{10});
            CHECK_EQ(plan.record_ids[change.first_record + 1], std::int64_t{12});
        }
    }
}

TEST(changesAreSortedChunkByChunk)
{
    const std::vector<StoredRecord> records{
        stored(1, LogAction::BlockBreak, 40, 64, 0, kStone, kAir),  // chunk (2, 0)
        stored(2, LogAction::BlockBreak, 1, 64, 1, kStone, kAir),   // chunk (0, 0)
        stored(3, LogAction::BlockBreak, 17, 64, 1, kStone, kAir),  // chunk (1, 0)
        stored(4, LogAction::BlockBreak, 2, 70, 2, kStone, kAir),   // chunk (0, 0) again
        stored(5, LogAction::BlockBreak, -1, 64, -1, kStone, kAir), // chunk (-1, -1)
    };
    const auto plan = basic_protect::planRollback(records, RollbackMode::Rollback);
    CHECK_EQ(plan.chunk_count, std::size_t{4});
    CHECK_EQ(plan.changes.front().position.x, -1);
    // The two changes of chunk (0, 0) are next to each other, lower y first.
    CHECK_EQ(plan.changes[1].position.y, 64);
    CHECK_EQ(plan.changes[2].position.y, 70);
}

TEST(recordsThatAreNotBlockChangesAreIgnored)
{
    const std::vector<StoredRecord> records{
        stored(1, LogAction::BlockBreak, 1, 64, 1, kStone, kAir),
        stored(2, LogAction::Interact, 1, 64, 1, kStone, kStone),
        stored(3, LogAction::SessionJoin, 0, 0, 0, 0, 0),
        stored(4, LogAction::ItemDrop, 5, 5, 5, 0, 9),
    };
    const auto plan = basic_protect::planRollback(records, RollbackMode::Rollback);
    CHECK_EQ(plan.changes.size(), std::size_t{1});
    CHECK_EQ(plan.ignored, std::size_t{3});
}

TEST(emptyInputGivesAnEmptyPlan)
{
    const auto plan = basic_protect::planRollback({}, RollbackMode::Rollback);
    CHECK(plan.changes.empty());
    CHECK(plan.record_ids.empty());
    CHECK_EQ(plan.chunk_count, std::size_t{0});
}

TEST(negativeCoordinatesGroupCorrectly)
{
    const std::vector<StoredRecord> records{
        stored(1, LogAction::BlockBreak, -1, 64, -1, kStone, kAir),
        stored(2, LogAction::BlockBreak, -1, 64, -1, kDirt, kAir),
        stored(3, LogAction::BlockBreak, -16, 64, -16, kStone, kAir), // same chunk as the others
        stored(4, LogAction::BlockBreak, -17, 64, -1, kStone, kAir),  // next chunk over
    };
    const auto plan = basic_protect::planRollback(records, RollbackMode::Rollback);
    CHECK_EQ(plan.changes.size(), std::size_t{3});
    CHECK_EQ(plan.chunk_count, std::size_t{2});
}
