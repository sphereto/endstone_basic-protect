#include "storage/log_store.h"

#include <algorithm>
#include <sqlite3.h>
#include <string_view>

namespace basic_protect {

namespace {

// A query may list at most this many actors, types or ids: SQLite limits how many values one statement can bind.
constexpr std::size_t kMaxListSize = 1000;

constexpr std::string_view kSchema = R"sql(
CREATE TABLE names (
    id   INTEGER PRIMARY KEY,
    name TEXT NOT NULL UNIQUE
);
CREATE TABLE log (
    id          INTEGER PRIMARY KEY,
    time        INTEGER NOT NULL,
    actor       INTEGER NOT NULL,
    action      INTEGER NOT NULL,
    dim         INTEGER NOT NULL,
    x           INTEGER NOT NULL,
    y           INTEGER NOT NULL,
    z           INTEGER NOT NULL,
    old_type    INTEGER NOT NULL,
    old_state   INTEGER NOT NULL,
    new_type    INTEGER NOT NULL,
    new_state   INTEGER NOT NULL,
    amount      INTEGER NOT NULL,
    rolled_back INTEGER NOT NULL DEFAULT 0,
    suspect          INTEGER NOT NULL DEFAULT 0,
    suspect_distance INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX log_pos   ON log (dim, x, z, y, time);
CREATE INDEX log_actor ON log (actor, time);
)sql";

// Format 1 had no suspect columns.
constexpr std::string_view kMigrateFrom1 = R"sql(
ALTER TABLE log ADD COLUMN suspect INTEGER NOT NULL DEFAULT 0;
ALTER TABLE log ADD COLUMN suspect_distance INTEGER NOT NULL DEFAULT 0;
)sql";

constexpr std::string_view kSelectColumns = "id, time, actor, action, dim, x, y, z, old_type, old_state, new_type, "
                                            "new_state, amount, rolled_back, suspect, suspect_distance";

std::string lastError(sqlite3 *db)
{
    return db != nullptr ? sqlite3_errmsg(db) : "out of memory";
}

// Runs statements that return no rows. Returns an error message, or an empty string.
std::string execute(sqlite3 *db, const char *sql)
{
    char *message = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &message) != SQLITE_OK) {
        std::string error = message != nullptr ? message : lastError(db);
        sqlite3_free(message);
        return error;
    }
    return {};
}

// A prepared statement that is finalized when it goes out of scope.
class Statement {
public:
    Statement(sqlite3 *db, const std::string &sql)
    {
        result_ = sqlite3_prepare_v2(db, sql.c_str(), static_cast<int>(sql.size()), &statement_, nullptr);
        if (result_ != SQLITE_OK) {
            error_ = lastError(db);
        }
    }
    ~Statement()
    {
        sqlite3_finalize(statement_);
    }
    Statement(const Statement &) = delete;
    Statement &operator=(const Statement &) = delete;

    [[nodiscard]] bool ok() const
    {
        return result_ == SQLITE_OK;
    }
    [[nodiscard]] const std::string &error() const
    {
        return error_;
    }

    void bind(int index, std::int64_t value)
    {
        sqlite3_bind_int64(statement_, index, value);
    }
    void bindText(int index, const std::string &text)
    {
        sqlite3_bind_text(statement_, index, text.c_str(), static_cast<int>(text.size()), SQLITE_TRANSIENT);
    }
    int step()
    {
        return sqlite3_step(statement_);
    }
    void reset()
    {
        sqlite3_reset(statement_);
        sqlite3_clear_bindings(statement_);
    }
    [[nodiscard]] std::int64_t column(int index) const
    {
        return sqlite3_column_int64(statement_, index);
    }
    [[nodiscard]] std::string columnText(int index) const
    {
        const unsigned char *text = sqlite3_column_text(statement_, index);
        return text != nullptr ? std::string(reinterpret_cast<const char *>(text)) : std::string();
    }

private:
    sqlite3_stmt *statement_ = nullptr;
    int result_ = SQLITE_OK;
    std::string error_;
};

// BEGIN IMMEDIATE ... COMMIT. If commit() is not reached, the destructor rolls everything back.
class Transaction {
public:
    explicit Transaction(sqlite3 *db) : db_(db)
    {
        error_ = execute(db_, "BEGIN IMMEDIATE");
        active_ = error_.empty();
    }
    ~Transaction()
    {
        if (active_) {
            execute(db_, "ROLLBACK");
        }
    }
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;

    [[nodiscard]] const std::string &beginError() const
    {
        return error_;
    }
    [[nodiscard]] std::string commit()
    {
        std::string error = execute(db_, "COMMIT");
        if (error.empty()) {
            active_ = false;
        }
        return error;
    }

private:
    sqlite3 *db_;
    bool active_ = false;
    std::string error_;
};

// The WHERE clause of a query. Values are always bound, never pasted into the SQL text.
struct SqlFilter {
    std::string where = "1=1";
    std::vector<std::int64_t> binds;
    std::string error;
};

std::string placeholders(std::size_t count)
{
    std::string text;
    for (std::size_t i = 0; i < count; ++i) {
        text += i == 0 ? "?" : ",?";
    }
    return text;
}

template <typename T>
void addInList(SqlFilter &filter, std::string_view column, const std::vector<T> &values, bool negate)
{
    filter.where += " AND ";
    filter.where += column;
    filter.where += negate ? " NOT IN (" : " IN (";
    filter.where += placeholders(values.size());
    filter.where += ")";
    for (const T value : values) {
        filter.binds.push_back(static_cast<std::int64_t>(value));
    }
}

SqlFilter buildFilter(const LogQuery &query)
{
    SqlFilter filter;
    if (query.actors.size() > kMaxListSize || query.actions.size() > kMaxListSize ||
        query.types.size() > kMaxListSize || query.exclude_types.size() > kMaxListSize) {
        filter.error = "The search lists too many names.";
        return filter;
    }

    if (query.since > 0) {
        filter.where += " AND time >= ?";
        filter.binds.push_back(query.since);
    }
    if (!query.actors.empty()) {
        addInList(filter, "actor", query.actors, false);
    }
    if (!query.actions.empty()) {
        addInList(filter, "action", query.actions, false);
    }
    if (!query.types.empty()) {
        filter.where += " AND (old_type IN (" + placeholders(query.types.size()) + ") OR new_type IN (" +
                        placeholders(query.types.size()) + "))";
        for (int pass = 0; pass < 2; ++pass) {
            for (const std::uint32_t type : query.types) {
                filter.binds.push_back(type);
            }
        }
    }
    if (!query.exclude_types.empty()) {
        addInList(filter, "old_type", query.exclude_types, true);
        addInList(filter, "new_type", query.exclude_types, true);
    }

    if (query.box) {
        const BlockBox &box = *query.box;
        filter.where += " AND dim = ? AND x BETWEEN ? AND ? AND y BETWEEN ? AND ? AND z BETWEEN ? AND ?";
        for (const std::int64_t value :
             {static_cast<std::int64_t>(box.dimension), std::int64_t{box.min_x}, std::int64_t{box.max_x},
              std::int64_t{box.min_y}, std::int64_t{box.max_y}, std::int64_t{box.min_z}, std::int64_t{box.max_z}}) {
            filter.binds.push_back(value);
        }
    }
    else if (query.dimension) {
        filter.where += " AND dim = ?";
        filter.binds.push_back(static_cast<std::int64_t>(*query.dimension));
    }

    if (query.rolled_back == RolledBackFilter::OnlyActive) {
        filter.where += " AND rolled_back = 0";
    }
    else if (query.rolled_back == RolledBackFilter::OnlyRolledBack) {
        filter.where += " AND rolled_back = 1";
    }
    return filter;
}

void bindAll(Statement &statement, const std::vector<std::int64_t> &values)
{
    int index = 1;
    for (const std::int64_t value : values) {
        statement.bind(index++, value);
    }
}

// Returns an empty optional for a row this version cannot understand (for example an action added by a newer version).
std::optional<StoredRecord> decodeRow(const Statement &row)
{
    const auto action = actionFromValue(static_cast<int>(row.column(3)));
    const std::int64_t dimension = row.column(4);
    if (!action || dimension < 0 || dimension > 255) {
        return std::nullopt;
    }
    StoredRecord stored;
    stored.id = row.column(0);
    stored.record.time = row.column(1);
    stored.record.actor = static_cast<std::uint32_t>(row.column(2));
    stored.record.action = *action;
    stored.record.dimension = static_cast<Dimension>(dimension);
    stored.record.x = static_cast<std::int32_t>(row.column(5));
    stored.record.y = static_cast<std::int32_t>(row.column(6));
    stored.record.z = static_cast<std::int32_t>(row.column(7));
    stored.record.old_type = static_cast<std::uint32_t>(row.column(8));
    stored.record.old_state = static_cast<std::uint32_t>(row.column(9));
    stored.record.new_type = static_cast<std::uint32_t>(row.column(10));
    stored.record.new_state = static_cast<std::uint32_t>(row.column(11));
    stored.record.amount = static_cast<std::int32_t>(row.column(12));
    stored.rolled_back = row.column(13) != 0;
    stored.record.suspect = static_cast<std::uint32_t>(row.column(14));
    stored.record.suspect_distance = static_cast<std::int32_t>(row.column(15));
    return stored;
}

} // namespace

LogStore::LogStore(sqlite3 *db) : db_(db) {}

LogStore::~LogStore()
{
    sqlite3_close(db_);
}

StoreResult<std::unique_ptr<LogStore>> LogStore::open(const std::string &path)
{
    sqlite3 *db = nullptr;
    if (sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        std::string error = "Cannot open the log database: " + lastError(db);
        sqlite3_close(db);
        return {nullptr, std::move(error)};
    }
    sqlite3_busy_timeout(db, 5000);

    std::unique_ptr<LogStore> store(new LogStore(db)); // the constructor is private, so make_unique cannot be used
    if (std::string error = store->prepareDatabase(); !error.empty()) {
        return {nullptr, std::move(error)};
    }
    return {std::move(store), {}};
}

std::string LogStore::prepareDatabase()
{
    int version = 0;
    {
        Statement statement(db_, "PRAGMA user_version");
        if (!statement.ok() || statement.step() != SQLITE_ROW) {
            return "Cannot read the log database version: " + statement.error();
        }
        version = static_cast<int>(statement.column(0));
    }
    if (version > kSchemaVersion) {
        return "The log database was written by a newer version of the plugin (format " + std::to_string(version) +
               ", this build understands " + std::to_string(kSchemaVersion) + "). Update the plugin.";
    }
    // Version 0 means a brand new file. If tables are already there, the file is not ours.
    if (version == 0) {
        Statement statement(db_, "SELECT COUNT(*) FROM sqlite_master WHERE name IN ('log', 'names')");
        if (!statement.ok() || statement.step() != SQLITE_ROW) {
            return "Cannot inspect the log database: " + statement.error();
        }
        if (statement.column(0) != 0) {
            return "The log database has tables but no format version. It was not created by this plugin, so it "
                   "was left untouched.";
        }
    }

    // Everything above only reads, so a refused file stays byte for byte as it was. From here on the file is ours.
    // WAL keeps readers and the writer out of each other's way; NORMAL syncs at checkpoints, which is safe against
    // a crashed process and risks only the last moments of data on a power cut.
    if (std::string error =
            execute(db_, "PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA temp_store=MEMORY;");
        !error.empty()) {
        return "Cannot configure the log database: " + error;
    }

    if (version == kSchemaVersion) {
        return {};
    }
    if (version == 1) {
        // All or nothing: if adding a column fails, the file stays in format 1 and nothing is lost.
        Transaction migration(db_);
        if (!migration.beginError().empty()) {
            return "Cannot upgrade the log database: " + migration.beginError();
        }
        const std::string upgrade =
            std::string(kMigrateFrom1) + "PRAGMA user_version = " + std::to_string(kSchemaVersion) + ";";
        if (std::string error = execute(db_, upgrade.c_str()); !error.empty()) {
            return "Cannot upgrade the log database: " + error;
        }
        if (std::string error = migration.commit(); !error.empty()) {
            return "Cannot upgrade the log database: " + error;
        }
        return {};
    }

    Transaction transaction(db_);
    if (!transaction.beginError().empty()) {
        return "Cannot create the log database: " + transaction.beginError();
    }
    const std::string create = std::string(kSchema) + "PRAGMA user_version = " + std::to_string(kSchemaVersion) + ";";
    if (std::string error = execute(db_, create.c_str()); !error.empty()) {
        return "Cannot create the log database: " + error;
    }
    if (std::string error = transaction.commit(); !error.empty()) {
        return "Cannot create the log database: " + error;
    }
    return {};
}

StoreResult<std::vector<NameEntry>> LogStore::loadNames() const
{
    const std::scoped_lock lock(mutex_);
    Statement statement(db_, "SELECT id, name FROM names ORDER BY id");
    if (!statement.ok()) {
        return {{}, statement.error()};
    }
    StoreResult<std::vector<NameEntry>> result;
    int code = SQLITE_OK;
    while ((code = statement.step()) == SQLITE_ROW) {
        result.value.push_back(NameEntry{static_cast<std::uint32_t>(statement.column(0)), statement.columnText(1)});
    }
    if (code != SQLITE_DONE) {
        return {{}, lastError(db_)};
    }
    return result;
}

StoreStatus LogStore::write(const std::vector<LogRecord> &records, const std::vector<NameEntry> &names)
{
    if (records.empty() && names.empty()) {
        return {};
    }
    const std::scoped_lock lock(mutex_);
    Transaction transaction(db_);
    if (!transaction.beginError().empty()) {
        return {"Cannot write to the log database: " + transaction.beginError()};
    }

    {
        Statement insert_name(db_, "INSERT OR IGNORE INTO names (id, name) VALUES (?, ?)");
        if (!insert_name.ok()) {
            return {insert_name.error()};
        }
        for (const NameEntry &entry : names) {
            insert_name.bind(1, entry.id);
            insert_name.bindText(2, entry.name);
            if (insert_name.step() != SQLITE_DONE) {
                return {"Cannot write a name: " + lastError(db_)};
            }
            insert_name.reset();
        }
    }
    {
        Statement insert_record(db_, "INSERT INTO log (time, actor, action, dim, x, y, z, old_type, old_state, "
                                     "new_type, new_state, amount, suspect, suspect_distance) "
                                     "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
        if (!insert_record.ok()) {
            return {insert_record.error()};
        }
        for (const LogRecord &record : records) {
            int index = 1;
            insert_record.bind(index++, record.time);
            insert_record.bind(index++, record.actor);
            insert_record.bind(index++, static_cast<std::int64_t>(record.action));
            insert_record.bind(index++, static_cast<std::int64_t>(record.dimension));
            insert_record.bind(index++, record.x);
            insert_record.bind(index++, record.y);
            insert_record.bind(index++, record.z);
            insert_record.bind(index++, record.old_type);
            insert_record.bind(index++, record.old_state);
            insert_record.bind(index++, record.new_type);
            insert_record.bind(index++, record.new_state);
            insert_record.bind(index++, record.amount);
            insert_record.bind(index++, record.suspect);
            insert_record.bind(index++, record.suspect_distance);
            if (insert_record.step() != SQLITE_DONE) {
                return {"Cannot write a log record: " + lastError(db_)};
            }
            insert_record.reset();
        }
    }
    if (std::string error = transaction.commit(); !error.empty()) {
        return {"Cannot save the log records: " + error};
    }
    return {};
}

StoreStatus LogStore::forEach(const LogQuery &query, const RecordCallback &callback) const
{
    const SqlFilter filter = buildFilter(query);
    if (!filter.error.empty()) {
        return {filter.error};
    }
    std::string sql =
        "SELECT " + std::string(kSelectColumns) + " FROM log WHERE " + filter.where +
        (query.order == ResultOrder::NewestFirst ? " ORDER BY time DESC, id DESC" : " ORDER BY time ASC, id ASC");
    std::vector<std::int64_t> binds = filter.binds;
    if (query.limit > 0) {
        sql += " LIMIT ?";
        binds.push_back(static_cast<std::int64_t>(query.limit));
    }

    const std::scoped_lock lock(mutex_);
    Statement statement(db_, sql);
    if (!statement.ok()) {
        return {statement.error()};
    }
    bindAll(statement, binds);
    int code = SQLITE_OK;
    while ((code = statement.step()) == SQLITE_ROW) {
        if (const auto stored = decodeRow(statement)) {
            if (!callback(*stored)) {
                return {};
            }
        }
    }
    if (code != SQLITE_DONE) {
        return {"Cannot read the log: " + lastError(db_)};
    }
    return {};
}

StoreResult<std::vector<StoredRecord>> LogStore::query(const LogQuery &query) const
{
    StoreResult<std::vector<StoredRecord>> result;
    const StoreStatus status = forEach(query, [&result](const StoredRecord &stored) {
        result.value.push_back(stored);
        return true;
    });
    if (!status.ok()) {
        return {{}, status.error};
    }
    return result;
}

StoreResult<std::int64_t> LogStore::count(const LogQuery &query) const
{
    const SqlFilter filter = buildFilter(query);
    if (!filter.error.empty()) {
        return {0, filter.error};
    }
    const std::scoped_lock lock(mutex_);
    Statement statement(db_, "SELECT COUNT(*) FROM log WHERE " + filter.where);
    if (!statement.ok()) {
        return {0, statement.error()};
    }
    bindAll(statement, filter.binds);
    if (statement.step() != SQLITE_ROW) {
        return {0, "Cannot count log records: " + lastError(db_)};
    }
    return {statement.column(0), {}};
}

StoreStatus LogStore::setRolledBack(const std::vector<std::int64_t> &ids, bool rolled_back)
{
    if (ids.empty()) {
        return {};
    }
    const std::scoped_lock lock(mutex_);
    Transaction transaction(db_);
    if (!transaction.beginError().empty()) {
        return {"Cannot update the log database: " + transaction.beginError()};
    }
    {
        Statement update(db_, "UPDATE log SET rolled_back = ? WHERE id = ?");
        if (!update.ok()) {
            return {update.error()};
        }
        for (const std::int64_t id : ids) {
            update.bind(1, rolled_back ? 1 : 0);
            update.bind(2, id);
            if (update.step() != SQLITE_DONE) {
                return {"Cannot update a log record: " + lastError(db_)};
            }
            update.reset();
        }
    }
    if (std::string error = transaction.commit(); !error.empty()) {
        return {"Cannot save the update: " + error};
    }
    return {};
}

StoreStatus LogStore::analyze()
{
    const std::scoped_lock lock(mutex_);
    // A full ANALYZE, on purpose: sampling it (analysis_limit) was measured to lose most of the benefit.
    if (std::string error = execute(db_, "ANALYZE"); !error.empty()) {
        return {"Cannot update the log statistics: " + error};
    }
    return {};
}

StoreResult<std::int64_t> LogStore::purgeBefore(std::int64_t time)
{
    const std::scoped_lock lock(mutex_);
    Statement purge(db_, "DELETE FROM log WHERE time < ?");
    if (!purge.ok()) {
        return {0, purge.error()};
    }
    purge.bind(1, time);
    if (purge.step() != SQLITE_DONE) {
        return {0, "Cannot purge the log: " + lastError(db_)};
    }
    return {sqlite3_changes64(db_), {}};
}

} // namespace basic_protect
