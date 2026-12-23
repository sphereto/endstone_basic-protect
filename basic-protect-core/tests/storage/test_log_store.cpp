#include "storage/log_store.h"
#include "test_framework.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sqlite3.h>

using basic_protect::BlockBox;
using basic_protect::BlockPosition;
using basic_protect::Dimension;
using basic_protect::LogAction;
using basic_protect::LogQuery;
using basic_protect::LogRecord;
using basic_protect::LogStore;
using basic_protect::NameEntry;
using basic_protect::ResultOrder;
using basic_protect::RolledBackFilter;

namespace {

std::unique_ptr<LogStore> openMemory()
{
    auto opened = LogStore::open(":memory:");
    CHECK(opened.ok());
    return std::move(opened.value);
}

LogRecord record(std::int64_t time, std::uint32_t actor, LogAction action, std::int32_t x, std::int32_t y,
                 std::int32_t z, std::uint32_t old_type = 0, std::uint32_t new_type = 0)
{
    LogRecord made;
    made.time = time;
    made.actor = actor;
    made.action = action;
    made.x = x;
    made.y = y;
    made.z = z;
    made.old_type = old_type;
    made.new_type = new_type;
    return made;
}

// A fresh empty directory for tests that need a real file.
std::filesystem::path temporaryDirectory(const std::string &name)
{
    const auto path = std::filesystem::temp_directory_path() / ("basic_protect_test_" + name);
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

} // namespace

TEST(storeWritesAndReadsRecordsBack)
{
    auto store = openMemory();
    LogRecord original = record(1000, 7, LogAction::BlockPlace, -5, 64, 33, 2, 3);
    original.old_state = 11;
    original.new_state = 12;
    original.amount = 4;
    original.dimension = Dimension::Nether;
    CHECK(store->write({original}, {}).ok());

    const auto found = store->query(LogQuery{});
    CHECK(found.ok());
    CHECK_EQ(found.value.size(), std::size_t{1});
    const LogRecord &read = found.value[0].record;
    CHECK_EQ(read.time, original.time);
    CHECK_EQ(read.actor, original.actor);
    CHECK(read.action == LogAction::BlockPlace);
    CHECK(read.dimension == Dimension::Nether);
    CHECK_EQ(read.x, -5);
    CHECK_EQ(read.y, 64);
    CHECK_EQ(read.z, 33);
    CHECK_EQ(read.old_type, 2u);
    CHECK_EQ(read.new_type, 3u);
    CHECK_EQ(read.old_state, 11u);
    CHECK_EQ(read.new_state, 12u);
    CHECK_EQ(read.amount, 4);
    CHECK(!found.value[0].rolled_back);
}

TEST(emptyWriteIsANoOp)
{
    auto store = openMemory();
    CHECK(store->write({}, {}).ok());
    CHECK_EQ(store->count(LogQuery{}).value, std::int64_t{0});
}

TEST(namesPersistAndCanBeWrittenTwice)
{
    auto store = openMemory();
    const std::vector<NameEntry> names{{1, "Steve"}, {2, "minecraft:stone"}};
    CHECK(store->write({}, names).ok());
    CHECK(store->write({}, names).ok()); // a retried flush
    const auto loaded = store->loadNames();
    CHECK(loaded.ok());
    CHECK_EQ(loaded.value.size(), std::size_t{2});
    CHECK_EQ(loaded.value[0].name, std::string("Steve"));
}

TEST(dataSurvivesClosingAndReopeningAFile)
{
    const auto directory = temporaryDirectory("reopen");
    const std::string path = (directory / "log.db").string();
    {
        auto opened = LogStore::open(path);
        CHECK(opened.ok());
        CHECK(opened.value->write({record(5, 1, LogAction::BlockBreak, 0, 0, 0)}, {{1, "Steve"}}).ok());
    }
    auto reopened = LogStore::open(path);
    CHECK(reopened.ok());
    CHECK_EQ(reopened.value->count(LogQuery{}).value, std::int64_t{1});
    CHECK_EQ(reopened.value->loadNames().value.size(), std::size_t{1});
    reopened.value.reset();
    std::filesystem::remove_all(directory);
}

TEST(newerDatabaseFormatIsRefusedAndLeftAlone)
{
    const auto directory = temporaryDirectory("newer");
    const std::string path = (directory / "log.db").string();
    {
        sqlite3 *db = nullptr;
        CHECK(sqlite3_open(path.c_str(), &db) == SQLITE_OK);
        sqlite3_exec(db, "CREATE TABLE log (id INTEGER); PRAGMA user_version = 99;", nullptr, nullptr, nullptr);
        sqlite3_close(db);
    }
    const auto opened = LogStore::open(path);
    CHECK(!opened.ok());
    CHECK(opened.error.find("newer") != std::string::npos);
    std::filesystem::remove_all(directory);
}

TEST(foreignDatabaseWithoutAVersionIsNotTouched)
{
    const auto directory = temporaryDirectory("foreign");
    const std::string path = (directory / "other.db").string();
    {
        sqlite3 *db = nullptr;
        CHECK(sqlite3_open(path.c_str(), &db) == SQLITE_OK);
        sqlite3_exec(db, "CREATE TABLE log (something TEXT);", nullptr, nullptr, nullptr);
        sqlite3_close(db);
    }
    CHECK(!LogStore::open(path).ok());
    std::filesystem::remove_all(directory);
}

TEST(cannotOpenAPathInAMissingFolder)
{
    const auto opened = LogStore::open("/nonexistent-folder-for-basic-protect/x/log.db");
    CHECK(!opened.ok());
    CHECK(!opened.error.empty());
}

TEST(filtersByActorActionAndTime)
{
    auto store = openMemory();
    CHECK(store
              ->write({record(100, 1, LogAction::BlockBreak, 0, 0, 0), record(200, 2, LogAction::BlockBreak, 0, 0, 0),
                       record(300, 1, LogAction::BlockPlace, 0, 0, 0)},
                      {})
              .ok());

    LogQuery by_actor;
    by_actor.actors = {1};
    CHECK_EQ(store->count(by_actor).value, std::int64_t{2});

    LogQuery by_action;
    by_action.actions = {LogAction::BlockBreak};
    CHECK_EQ(store->count(by_action).value, std::int64_t{2});

    LogQuery by_time;
    by_time.since = 200;
    CHECK_EQ(store->count(by_time).value, std::int64_t{2});

    LogQuery combined;
    combined.actors = {1};
    combined.actions = {LogAction::BlockPlace};
    combined.since = 250;
    CHECK_EQ(store->count(combined).value, std::int64_t{1});
}

TEST(typeFilterMatchesOldOrNewTypeAndExcludeRemovesBoth)
{
    auto store = openMemory();
    CHECK(store
              ->write({record(1, 1, LogAction::BlockBreak, 0, 0, 0, /*old*/ 10, 0),
                       record(2, 1, LogAction::BlockPlace, 0, 0, 0, 0, /*new*/ 10),
                       record(3, 1, LogAction::BlockPlace, 0, 0, 0, 10, 20),
                       record(4, 1, LogAction::BlockPlace, 0, 0, 0, 0, 30)},
                      {})
              .ok());

    LogQuery include;
    include.types = {10};
    CHECK_EQ(store->count(include).value, std::int64_t{3});

    LogQuery exclude;
    exclude.exclude_types = {10};
    CHECK_EQ(store->count(exclude).value, std::int64_t{1});
}

TEST(boxFilterUsesDimensionAndExactCoordinates)
{
    auto store = openMemory();
    LogRecord nether = record(1, 1, LogAction::BlockBreak, 5, 64, 5);
    nether.dimension = Dimension::Nether;
    CHECK(store
              ->write({record(1, 1, LogAction::BlockBreak, 5, 64, 5), record(2, 1, LogAction::BlockBreak, 6, 64, 5),
                       record(3, 1, LogAction::BlockBreak, -5, 64, -5), record(4, 1, LogAction::BlockBreak, 5, 90, 5),
                       record(5, 1, LogAction::BlockBreak, 500, 64, 500), nether},
                      {})
              .ok());

    LogQuery exact;
    exact.box = BlockBox::around(BlockPosition{Dimension::Overworld, 5, 64, 5}, 0);
    CHECK_EQ(store->count(exact).value, std::int64_t{1});

    LogQuery nearby;
    nearby.box = BlockBox::around(BlockPosition{Dimension::Overworld, 0, 64, 0}, 10);
    CHECK_EQ(store->count(nearby).value, std::int64_t{3}); // (5,64,5) (6,64,5) (-5,64,-5)

    LogQuery nether_only;
    nether_only.dimension = Dimension::Nether;
    CHECK_EQ(store->count(nether_only).value, std::int64_t{1});
}

TEST(boxFilterWorksAcrossNegativeChunkBorders)
{
    auto store = openMemory();
    CHECK(
        store->write({record(1, 1, LogAction::BlockBreak, -1, 0, -1), record(2, 1, LogAction::BlockBreak, 0, 0, 0)}, {})
            .ok());
    LogQuery query;
    query.box = BlockBox::around(BlockPosition{Dimension::Overworld, 0, 0, 0}, 1);
    CHECK_EQ(store->count(query).value, std::int64_t{2});
}

TEST(orderLimitAndTieBreaking)
{
    auto store = openMemory();
    CHECK(store
              ->write({record(10, 1, LogAction::BlockBreak, 1, 0, 0), record(20, 1, LogAction::BlockBreak, 2, 0, 0),
                       record(20, 1, LogAction::BlockBreak, 3, 0, 0), record(30, 1, LogAction::BlockBreak, 4, 0, 0)},
                      {})
              .ok());

    LogQuery newest;
    newest.order = ResultOrder::NewestFirst;
    newest.limit = 3;
    const auto newest_found = store->query(newest);
    CHECK_EQ(newest_found.value.size(), std::size_t{3});
    CHECK_EQ(newest_found.value[0].record.x, 4);
    CHECK_EQ(newest_found.value[1].record.x, 3); // same time: the later write comes first
    CHECK_EQ(newest_found.value[2].record.x, 2);

    LogQuery oldest;
    oldest.order = ResultOrder::OldestFirst;
    const auto oldest_found = store->query(oldest);
    CHECK_EQ(oldest_found.value.front().record.x, 1);
    CHECK_EQ(oldest_found.value.back().record.x, 4);
}

TEST(rolledBackFlagFiltersAndToggles)
{
    auto store = openMemory();
    CHECK(store
              ->write({record(1, 1, LogAction::BlockBreak, 0, 0, 0), record(2, 1, LogAction::BlockBreak, 1, 0, 0),
                       record(3, 1, LogAction::BlockBreak, 2, 0, 0)},
                      {})
              .ok());
    const auto all = store->query(LogQuery{});
    CHECK(store->setRolledBack({all.value[0].id, all.value[1].id}, true).ok());

    LogQuery active;
    active.rolled_back = RolledBackFilter::OnlyActive;
    CHECK_EQ(store->count(active).value, std::int64_t{1});

    LogQuery done;
    done.rolled_back = RolledBackFilter::OnlyRolledBack;
    CHECK_EQ(store->count(done).value, std::int64_t{2});

    CHECK(store->setRolledBack({all.value[0].id}, false).ok());
    CHECK_EQ(store->count(done).value, std::int64_t{1});
    CHECK(store->setRolledBack({}, true).ok());
}

TEST(purgeDeletesOnlyOlderRecords)
{
    auto store = openMemory();
    CHECK(store
              ->write({record(10, 1, LogAction::BlockBreak, 0, 0, 0), record(20, 1, LogAction::BlockBreak, 0, 0, 0),
                       record(30, 1, LogAction::BlockBreak, 0, 0, 0)},
                      {})
              .ok());
    const auto purged = store->purgeBefore(20);
    CHECK(purged.ok());
    CHECK_EQ(purged.value, std::int64_t{1});
    CHECK_EQ(store->count(LogQuery{}).value, std::int64_t{2});
}

TEST(forEachCanStopEarly)
{
    auto store = openMemory();
    std::vector<LogRecord> many;
    for (int i = 0; i < 20; ++i) {
        many.push_back(record(i + 1, 1, LogAction::BlockBreak, i, 0, 0));
    }
    CHECK(store->write(many, {}).ok());
    int seen = 0;
    CHECK(store
              ->forEach(LogQuery{},
                        [&seen](const basic_protect::StoredRecord &) {
                            return ++seen < 5;
                        })
              .ok());
    CHECK_EQ(seen, 5);
}

TEST(hostileNamesAndHugeListsCannotBreakTheQuery)
{
    auto store = openMemory();
    const std::string nasty = "x'); DROP TABLE log; --";
    CHECK(store->write({record(1, 1, LogAction::BlockBreak, 0, 0, 0)}, {{1, nasty}}).ok());
    CHECK_EQ(store->count(LogQuery{}).value, std::int64_t{1});
    CHECK_EQ(store->loadNames().value[0].name, nasty);

    LogQuery too_many;
    too_many.actors.assign(1001, 1);
    CHECK(!store->count(too_many).ok());
}

TEST(manyRecordsInOneBatch)
{
    auto store = openMemory();
    std::vector<LogRecord> batch;
    for (int i = 0; i < 20000; ++i) {
        batch.push_back(record(i, 1, LogAction::BlockBreak, i % 500, 64, i / 500));
    }
    CHECK(store->write(batch, {}).ok());
    CHECK_EQ(store->count(LogQuery{}).value, std::int64_t{20000});
}

TEST(analyzeKeepsTheDataAndWorksOnAnEmptyLog)
{
    auto store = openMemory();
    CHECK(store->analyze().ok());
    CHECK(store->write({record(1, 1, LogAction::BlockBreak, 0, 0, 0)}, {}).ok());
    CHECK(store->analyze().ok());
    CHECK_EQ(store->count(LogQuery{}).value, std::int64_t{1});
}

TEST(aFormatOneDatabaseIsUpgradedAndKeepsItsRecords)
{
    const auto directory = temporaryDirectory("migrate");
    const std::string path = (directory / "log.db").string();
    {
        sqlite3 *db = nullptr;
        CHECK(sqlite3_open(path.c_str(), &db) == SQLITE_OK);
        const char *format_one =
            "CREATE TABLE names (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE);"
            "CREATE TABLE log (id INTEGER PRIMARY KEY, time INTEGER NOT NULL, actor INTEGER NOT NULL,"
            " action INTEGER NOT NULL, dim INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL,"
            " z INTEGER NOT NULL, old_type INTEGER NOT NULL, old_state INTEGER NOT NULL, new_type INTEGER NOT NULL,"
            " new_state INTEGER NOT NULL, amount INTEGER NOT NULL, rolled_back INTEGER NOT NULL DEFAULT 0);"
            "INSERT INTO log VALUES (1, 100, 7, 1, 0, 1, 2, 3, 4, 0, 0, 0, 0, 0);"
            "PRAGMA user_version = 1;";
        CHECK(sqlite3_exec(db, format_one, nullptr, nullptr, nullptr) == SQLITE_OK);
        sqlite3_close(db);
    }
    {
        auto opened = LogStore::open(path);
        CHECK(opened.ok());
        const auto found = opened.value->query(LogQuery{});
        CHECK_EQ(found.value.size(), std::size_t{1});
        CHECK_EQ(found.value[0].record.actor, 7u);
        CHECK_EQ(found.value[0].record.suspect, 0u);

        LogRecord suspected = record(200, 7, LogAction::BlockExplode, 0, 0, 0);
        suspected.suspect = 9;
        suspected.suspect_distance = 4;
        CHECK(opened.value->write({suspected}, {}).ok());
        CHECK_EQ(opened.value->query(LogQuery{}).value[0].record.suspect, 9u);
        CHECK_EQ(opened.value->query(LogQuery{}).value[0].record.suspect_distance, 4);
    }
    CHECK(LogStore::open(path).ok()); // upgrading happens once
    std::filesystem::remove_all(directory);
}

TEST(aRefusedDatabaseIsNotChangedByASingleByte)
{
    const auto directory = temporaryDirectory("untouched");
    const std::string path = (directory / "other.db").string();
    {
        sqlite3 *db = nullptr;
        CHECK(sqlite3_open(path.c_str(), &db) == SQLITE_OK);
        sqlite3_exec(db, "CREATE TABLE log (something TEXT);", nullptr, nullptr, nullptr);
        sqlite3_close(db);
    }
    const auto contents = [&path]() {
        std::ifstream stream(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    };
    const std::string before = contents();
    CHECK(!LogStore::open(path).ok());
    CHECK(contents() == before);
    std::filesystem::remove_all(directory);
}
