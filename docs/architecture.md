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
