# Architecture

| Package | Responsibility | Uses Endstone |
|---------|----------------|---------------|
| `packages/basic-protect-core` | Logic and data, unit tested without a server | No |
| `packages/basic-protect-plugin` | Lifecycle, commands and events; calls into the core | Yes |

The dependency goes one way: the plugin uses the core. Both are linked into one binary, so server owners install one file.

Inside `src/`, folders are named after features. Add a package only for a real boundary, not for each feature.

## Log engine (core package)

Event handlers do almost nothing: they build a small `LogRecord` (names are integer ids from the `NameTable`) and push
it into the `ChunkBuffer`, which keeps records grouped by chunk. A periodic task on the main thread takes the buffer
and the new names and hands that plain data to an async task, which writes one transaction to the `LogStore`. The async
task never touches the Endstone API.

| Folder | Responsibility |
|--------|----------------|
| `logging/` | `LogRecord`, `LogAction`, chunk and box types, `NameTable` (interning), `ChunkBuffer` (write buffer) |
| `query/` | filter syntax parser, time spans, turning names into ids (`LogQuery`) |
| `storage/` | `LogStore`: SQLite database, schema version, batched writes, parameterized queries |

Decisions worth knowing:

- **Block identity is split into a type and a state** (`minecraft:oak_stairs` and `facing=north,...`), both interned, so
  `i:oak_stairs` finds every orientation and a rollback can still restore the exact state.
- **Two indexes** (exact position, actor). A third index on the chunk was built first and removed: on 1 million
  records SQLite never chose it, and dropping it made writes 52% faster (90k to 137k records/s) and the database 25%
  smaller. The chunk grouping lives in the write buffer instead, where it does help. Measure before adding an index.
- **Run `LogStore::analyze()` now and then.** Without fresh statistics SQLite picked a worse plan for player + radius
  searches (80 ms instead of 24 ms on 1 million records).
- **The buffer is bounded.** If the database falls behind, new records are dropped and counted rather than growing
  memory without limit.
- **A failed flush loses nothing:** records go back into the buffer and names stay unsaved, so the next flush retries.
- **The database format is versioned** (`PRAGMA user_version`). A database from a newer version is refused, and a
  file that is not ours is never modified.
- SQLite 3.46.0 is vendored in `third_party/sqlite/` (public domain) and built as a separate C library.

## Plugin side: threads and ordering

| Folder | Responsibility |
|--------|----------------|
| `logging/` | `LogService` (buffer, names, timers), `StorageWorker` (one database operation at a time), the block event listener |
| `lookup/` | `/bp lookup` and the code that sends query results back to a player or the console |
| `inspector/` | inspect mode: cancels clicks while on and shows a block's history |

- Handlers only build a `LogRecord` and push it into the buffer (main thread). A repeating task asks the
  `StorageWorker` to flush.
- **Async code never touches the Endstone API.** Each database operation has three parts: `begin` (main thread, collects
  plain data), the work (another thread, plain data only), and `finish` (main thread, may use Endstone).
- **Operations run strictly in order, one at a time.** A lookup first queues a flush, so the database holds everything
  logged before the command; and a flush never overlaps a lookup, so a record is never missing or shown twice.
- A reply remembers the recipient by UUID, not by pointer, because the player may leave while the database works.
- The listeners that log run at `Monitor` priority and ignore cancelled events; the inspector runs earlier and cancels
  clicks while inspect mode is on, so inspecting never creates log entries.

## Rollback

| Piece | Where | Responsibility |
|-------|-------|----------------|
| `planRollback` | core `rollback/` | records in apply order -> one final write per block, sorted chunk by chunk, with the log entries each write settles |
| `WorldApplier` | plugin `rollback/` | writes the blocks a few per tick, only into loaded chunks, journaling what it overwrote |
| `RollbackCommand` | plugin `rollback/` | filters, search, confirmation, applying, marking entries, undo |

Decisions worth knowing:

- **Order decides the result.** A rollback reads entries newest first and writes each block's *old* value, so a block
  ends as it was before its oldest entry; a restore reads oldest first and writes the *new* value. The planner keeps
  one write per block (the last one wins) instead of replaying every step.
- **Bedrock ignores writes to unloaded chunks without an error**, and reads there look like air. So the applier checks
  `getLoadedChunks()` in the same tick as it writes, defers blocks in other chunks, and reports what it had to skip.
  Entries are marked rolled back only for blocks that were really written or already correct, so re-running is safe.
- **Undo uses a journal, not the log.** The log says what *should* have been there; the journal says what *was*.
- **No physics** (`setData(data, false)`), so rolling back does not trigger cascades.
- **The tick budget is a count and a time limit** (1,000 blocks or 2 ms); progress is reported every 3 seconds.

## Log sources

Each source group is one listener class in `logging/`, built on the shared helpers in `record_support`:

| Listener | Events | Notes |
|----------|--------|-------|
| `BlockLogListener` | block break, block place | |
| `ExplosionLogListener` | actor explode, block explode | one record per destroyed block; the cause is a `#name` from `causeName` |
| `MobLogListener` | actor death, actor spawn | a death is a *kill* when a player is the ultimate cause (`DamageSource::getActor`), else a *death* |
| `ItemLogListener` | player drop item, player pickup item | item type and amount |
| `SessionLogListener` | player join, player quit | |

A listener is created and registered only when its switch in `LogSettings` is on. Handlers never let an exception
escape: errors are counted for `/bp status`.

## Configuration

`config/` in the core holds the model (`PluginConfig`), the TOML parser (toml++, vendored) and `RecordFilter`. The
plugin's `ConfigHolder` reads the file and swaps values on `/bp reload`, on the main thread only; async code gets the
values it needs by copy. Options fixed at startup (log sources, database file, flush interval, buffer size) keep their
running values on reload (`withRestartOptionsKept`), so nothing is half-applied.

The explosion guess is stored in its own columns (`suspect`, `suspect_distance`, database format 2) instead of as the
actor, so it can never be mistaken for fact or drive a rollback.
