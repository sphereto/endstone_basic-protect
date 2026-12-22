// The whole chain without a server: log changes into a real (in-memory) store, search with the same query shapes the
// commands use, plan, apply the plan to a pretend world, and mark the entries.

#include "rollback/rollback_plan.h"
#include "storage/log_store.h"
#include "test_framework.h"

#include <map>
#include <tuple>

using basic_protect::LogAction;
using basic_protect::LogQuery;
using basic_protect::LogRecord;
using basic_protect::LogStore;
using basic_protect::ResultOrder;
using basic_protect::RollbackMode;
using basic_protect::RolledBackFilter;

namespace {

constexpr std::uint32_t kAir = 0;
constexpr std::uint32_t kStone = 1;
constexpr std::uint32_t kDirt = 2;
constexpr std::uint32_t kWood = 3;
constexpr std::uint32_t kGold = 4;
constexpr std::uint32_t kTorch = 5;
constexpr std::uint32_t kSteve = 10;
constexpr std::uint32_t kAlex = 11;

using Pos = std::tuple<int, int, int>;

// A pretend world: block type id by position (missing = air).
struct World {
    std::map<Pos, std::uint32_t> blocks;

    std::uint32_t at(int x, int y, int z) const
    {
        const auto found = blocks.find({x, y, z});
        return found == blocks.end() ? kAir : found->second;
    }
    void set(int x, int y, int z, std::uint32_t type)
    {
        if (type == kAir) {
            blocks.erase({x, y, z});
        }
        else {
            blocks[{x, y, z}] = type;
        }
    }
    bool operator==(const World &other) const
    {
        return blocks == other.blocks;
    }
};

// Plays a player action in the world and logs it, the way the listeners do.
struct Session {
    World world;
    std::vector<LogRecord> log;
    std::int64_t clock = 1000;

    void breakBlock(std::uint32_t actor, int x, int y, int z)
    {
        LogRecord record;
        record.time = ++clock;
        record.actor = actor;
        record.action = LogAction::BlockBreak;
        record.x = x;
        record.y = y;
        record.z = z;
        record.old_type = world.at(x, y, z);
        log.push_back(record);
        world.set(x, y, z, kAir);
    }
    void placeBlock(std::uint32_t actor, int x, int y, int z, std::uint32_t type)
    {
        LogRecord record;
        record.time = ++clock;
        record.actor = actor;
        record.action = LogAction::BlockPlace;
        record.x = x;
        record.y = y;
        record.z = z;
        record.old_type = world.at(x, y, z);
        record.new_type = type;
        log.push_back(record);
        world.set(x, y, z, type);
    }
};

void applyPlan(World &world, const basic_protect::RollbackPlan &plan)
{
    for (const basic_protect::BlockChange &change : plan.changes) {
        world.set(change.position.x, change.position.y, change.position.z, change.type);
    }
}

} // namespace

TEST(rollbackThenRestoreOfOnePlayersChangesThroughTheStore)
{
    Session session;
    session.world.set(0, 64, 0, kStone);
    session.world.set(1, 64, 0, kDirt);
    const World before_anything = session.world;

    session.breakBlock(kSteve, 0, 64, 0);
    session.placeBlock(kSteve, 0, 64, 0, kWood); // replaces what he broke
    session.breakBlock(kSteve, 1, 64, 0);
    session.placeBlock(kSteve, 2, 64, 0, kGold);
    session.placeBlock(kAlex, 5, 64, 5, kTorch); // someone else, somewhere else
    const World after_everything = session.world;

    auto opened = LogStore::open(":memory:");
    CHECK(opened.ok());
    LogStore &store = *opened.value;
    CHECK(store.write(session.log, {}).ok());

    // Rollback of Steve: newest first, only entries still active.
    LogQuery rollback_query;
    rollback_query.actors = {kSteve};
    rollback_query.rolled_back = RolledBackFilter::OnlyActive;
    rollback_query.order = ResultOrder::NewestFirst;
    const auto rows = store.query(rollback_query);
    CHECK(rows.ok());
    CHECK_EQ(rows.value.size(), std::size_t{4});
    const auto rollback_plan = basic_protect::planRollback(rows.value, RollbackMode::Rollback);
    applyPlan(session.world, rollback_plan);

    // Steve's changes are gone, Alex's torch is still there.
    CHECK_EQ(session.world.at(0, 64, 0), kStone);
    CHECK_EQ(session.world.at(1, 64, 0), kDirt);
    CHECK_EQ(session.world.at(2, 64, 0), kAir);
    CHECK_EQ(session.world.at(5, 64, 5), kTorch);
    World expected = before_anything;
    expected.set(5, 64, 5, kTorch);
    CHECK(session.world == expected);

    CHECK(store.setRolledBack(rollback_plan.record_ids, true).ok());

    // The same rollback again finds nothing to do.
    CHECK(store.query(rollback_query).value.empty());

    // Restore: oldest first, only entries that were rolled back.
    LogQuery restore_query;
    restore_query.actors = {kSteve};
    restore_query.rolled_back = RolledBackFilter::OnlyRolledBack;
    restore_query.order = ResultOrder::OldestFirst;
    const auto restore_rows = store.query(restore_query);
    CHECK_EQ(restore_rows.value.size(), std::size_t{4});
    const auto restore_plan = basic_protect::planRollback(restore_rows.value, RollbackMode::Restore);
    applyPlan(session.world, restore_plan);
    CHECK(session.world == after_everything);

    CHECK(store.setRolledBack(restore_plan.record_ids, false).ok());
    CHECK_EQ(store.query(rollback_query).value.size(), std::size_t{4}); // active again
    CHECK(store.query(restore_query).value.empty());
}

TEST(rollbackOfARegionLeavesEverythingElseAlone)
{
    Session session;
    session.world.set(0, 64, 0, kStone);
    session.world.set(100, 64, 100, kStone);
    session.breakBlock(kSteve, 0, 64, 0);
    session.breakBlock(kSteve, 100, 64, 100); // far away

    auto opened = LogStore::open(":memory:");
    CHECK(opened.value->write(session.log, {}).ok());

    LogQuery nearby;
    nearby.box = basic_protect::BlockBox::around({basic_protect::Dimension::Overworld, 0, 64, 0}, 10);
    nearby.order = ResultOrder::NewestFirst;
    const auto plan = basic_protect::planRollback(opened.value->query(nearby).value, RollbackMode::Rollback);
    applyPlan(session.world, plan);
    CHECK_EQ(session.world.at(0, 64, 0), kStone);
    CHECK_EQ(session.world.at(100, 64, 100), kAir); // outside the radius: not rolled back
}

TEST(rollingBackOnlyPartOfTheHistoryOfABlockEndsInTheMiddleState)
{
    // Steve places stone, Alex breaks it, Steve places dirt there. Rolling back only Alex's break must put the stone
    // back at that moment in time; because Steve's later dirt is a different record, a rollback of Alex alone writes
    // stone (the block before Alex's break).
    Session session;
    session.placeBlock(kSteve, 0, 64, 0, kStone);
    session.breakBlock(kAlex, 0, 64, 0);
    session.placeBlock(kSteve, 0, 64, 0, kDirt);

    auto opened = LogStore::open(":memory:");
    CHECK(opened.value->write(session.log, {}).ok());
    LogQuery alex;
    alex.actors = {kAlex};
    alex.order = ResultOrder::NewestFirst;
    const auto plan = basic_protect::planRollback(opened.value->query(alex).value, RollbackMode::Rollback);
    applyPlan(session.world, plan);
    CHECK_EQ(session.world.at(0, 64, 0), kStone);
}
