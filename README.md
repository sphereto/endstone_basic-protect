# basic-protect

[![CI](https://github.com/Sphereto/endstone_basic-protect/actions/workflows/ci.yml/badge.svg)](https://github.com/Sphereto/endstone_basic-protect/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/Sphereto/endstone_basic-protect)](https://github.com/Sphereto/endstone_basic-protect/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

CoreProtect-style block, mob and player action logging with fast rollback for Endstone Bedrock servers

An [Endstone](https://endstone.dev) plugin for Minecraft Bedrock Dedicated Server, written in C++.

## Compatibility

| basic-protect | Endstone |
|----------|----------|
| latest   | 0.11.x |

## Install

1. Download the file for your OS from the [latest release](https://github.com/Sphereto/endstone_basic-protect/releases/latest):
   `endstone_basic_protect-v<version>.so` (Linux) or `endstone_basic_protect-v<version>.dll` (Windows).
2. **Delete any older `endstone_basic_protect-v*` file from your server's `plugins/` folder** (the server loads every
   plugin file it finds, so two versions side by side would conflict).
3. Put the new file in `plugins/`.
4. Restart the server.

Each release also contains `.pdb` files (Windows crash-trace symbols); you do not need them to run the plugin.
`SHA256SUMS.txt` lets you verify your download.

## Status

Early development. This version logs player block changes, explosions, mob kills and player sessions, lets admins
**look them up**, **inspect blocks**, and **roll back, restore and undo** block changes. Everything is set in
[config.toml](#configuration). See
[docs/verification.md](docs/verification.md) for what has and has not been tried on a real server.

## What is logged

| Source | `a:` name | On by default | Rollback |
|--------|-----------|---------------|----------|
| A player breaks a block | `break` | yes | yes |
| A player places a block | `place` | yes | yes |
| Blocks destroyed by an explosion (cause shown as `#tnt`, `#creeper`, ...) | `explode` | yes | yes |
| A player kills a mob (including with arrows) | `mob-kill` | yes | no |
| A mob dies of anything else (fall, fire, another mob) | `mob-death` | no | no |
| A mob appears | `mob-spawn` | no (very frequent) | no |
| A player drops an item | `drop` | no | no |
| A player picks up an item | `pickup` | no (very frequent) | no |
| A player joins or leaves | `join`, `quit` | yes | no |

Group names for `a:`: `block` (break and place), `mob`, `item`, `session`.

Things the game does not tell plugins, so they cannot be logged: who lit a TNT block or provoked a creeper (the cause
is the exploding thing, not a player), and item moves in chests. A log source that is switched off has no event
handler at all, so it costs nothing. Switch sources in the `[logging]` section of `config.toml`.

## Commands

`/bp` (alias `/basicprotect`). Everything is off for normal players: see Permissions.

| Command | Description | Permission |
|---------|-------------|------------|
| `/bp help` | Show the commands and filter syntax | any BasicProtect permission |
| `/bp inspect` | Toggle inspect mode: left-click a block for its history, right-click for the spot next to it | `basic_protect.command.inspect` |
| `/bp lookup <filters>` | Show the newest matching log entries (up to 15) | `basic_protect.command.lookup` |
| `/bp rollback <filters>` | Put blocks back as they were before the matching changes. Needs `t:` and `u:` or `r:` | `basic_protect.command.rollback` |
| `/bp restore <filters>` | Redo changes that were rolled back (same filters) | `basic_protect.command.rollback` |
| `/bp confirm` | Go ahead with a big rollback or restore that asked for confirmation | `basic_protect.command.rollback` |
| `/bp undo` | Put the blocks back as they were right before your last rollback or restore | `basic_protect.command.rollback` |
| `/bp reload` | Reread `config.toml` | `basic_protect.command.reload` |
| `/bp status` | Show buffer, write and database counters | `basic_protect.command.status` |

### Filters for `/bp lookup`

A lookup needs at least `u:` or `r:`. Names with spaces go in quotes: `u:"Steve Smith"`.

| Filter | Meaning | Example |
|--------|---------|---------|
| `u:` | players or causes (`#tnt`), comma separated | `u:Steve,Alex` |
| `t:` | how far back: weeks `w`, days `d`, hours `h`, minutes `m`, seconds `s` (at most 10 years) | `t:3d2h30m` |
| `r:` | radius in blocks around you (up to 100) | `r:20` |
| `a:` | actions: `break`, `place`, `explode`, `mob-kill`, `join`, ... or a group (`block`, `mob`, `item`, `session`) | `a:break` |
| `i:` | only these block types (`stone` means `minecraft:stone`) | `i:stone,dirt` |
| `e:` | leave out these block types | `e:grass_block` |
| `d:` | dimension: `overworld`, `nether`, `end` (not together with `r:` unless it is your own dimension) | `d:nether` |

Example: `/bp lookup u:Steve t:1h r:20 a:break`

### Rolling back

`/bp rollback u:Steve t:1h` puts back everything Steve changed in the last hour. `/bp restore` with the same filters
redoes it. `a:` can only name block actions (`break`, `place`, `block`, ...).

- Operations with 2,000 or more log entries show a summary and wait for `/bp confirm` (30 seconds).
- Blocks are written a few per tick (at most 1,000 and about 2 ms per tick), so the server keeps running. Writes use
  no physics, so sand and water do not cascade.
- A search that matches more than 500,000 entries is refused: use a shorter `t:` or a smaller `r:`.
- Only one rollback, restore or undo runs at a time.
- `/bp undo` puts back what was *actually* in the world just before the last operation, not what the log says, so it
  also works when other things changed the area in between. It overwrites changes made since.
- Blocks in chunks that are not loaded wait up to 30 seconds, then are skipped and reported. Their log entries stay
  active, so running the same command again finishes the job. Rolling back the same entries twice is harmless.

**What a rollback does not bring back:** the contents of chests and other containers, sign text, and anything that is
not a plain block (items, mobs). Two-block objects such as doors and beds are restored only if both halves were logged.
Rolling back a destroyed chest gives you an empty chest.

## Permissions

| Permission | Description | Default |
|------------|-------------|---------|
| `basic_protect.command` | Every BasicProtect command | operators |
| `basic_protect.command.lookup` | Use `/bp lookup` | operators |
| `basic_protect.command.inspect` | Use `/bp inspect` | operators |
| `basic_protect.command.rollback` | Use `/bp rollback`, `/bp restore`, `/bp confirm`, `/bp undo` (they change the world) | operators |
| `basic_protect.command.reload` | Use `/bp reload` | operators |
| `basic_protect.command.status` | Use `/bp status` | operators |

## Configuration

The first start writes `config.toml` in the plugin's data folder, with every option and a comment. Edit it and run
`/bp reload`. A wrong or misspelled option is reported and its default is used; a file that is not valid TOML stops the
plugin at startup (on `/bp reload` it changes nothing and tells you the line). Options marked "restart" keep their old
value until the server restarts, and `/bp reload` says so.

| Option | Default | Meaning |
|--------|---------|---------|
| `logging.*` (restart) | see "What is logged" | which events are recorded |
| `filters.dimensions` | all three | only these dimensions are logged |
| `filters.ignore_players` | none | players whose actions are never logged |
| `filters.ignore_blocks` | none | block types never logged |
| `filters.ignore_mobs` | none | mob types never logged |
| `storage.database_file` (restart) | `log.db` | file name in the data folder |
| `storage.flush_interval_seconds` (restart) | 5 | how often buffered records are written |
| `storage.flush_threshold` | 20000 | write early when this many are waiting |
| `storage.max_buffered_records` (restart) | 200000 | beyond this, new records are dropped and counted |
| `storage.retention_days` | 0 (keep all) | delete older records at startup and then daily |
| `lookup.max_radius` | 100 | largest `r:` for lookup, rollback and restore |
| `lookup.rows_shown` | 15 | results shown by `/bp lookup` |
| `rollback.max_records` | 500000 | larger searches are refused |
| `rollback.confirm_threshold` | 2000 | from this size, `/bp confirm` is required (0: always) |
| `rollback.confirm_timeout_seconds` | 30 | how long a confirmation stays valid |
| `rollback.max_changes_per_tick` | 1000 | block writes per tick... |
| `rollback.tick_budget_ms` | 2 | ...and time per tick |
| `rollback.unloaded_chunk_wait_seconds` | 30 | then blocks in unloaded chunks are skipped |
| `rollback.progress_interval_seconds` | 3 | how often progress is reported |
| `experimental.suspect_player_for_explosions` | false | see below |
| `experimental.suspect_radius` | 32 | how near a player must be to be named |

### Experimental: who caused an explosion?

The game does not tell plugins who lit TNT or provoked a creeper. With `suspect_player_for_explosions = true`, each
explosion also notes the **nearest player at the moment of the blast**, within `suspect_radius` blocks:

`#tnt exploded minecraft:oak_planks (nearest player, a guess: Steve, 6 blocks)`

**Treat it as a lead, never as proof.** It is often right for creepers and for TNT lit by hand nearby. It is wrong or
empty for TNT cannons, redstone and timers, anyone who lit it and ran, and it can name a bystander. So the guess is
kept apart from the cause: `u:Steve` does not match it, and no rollback depends on it. Check the other entries
(who placed the TNT: `/bp lookup a:place i:tnt r:30 t:1h`) before acting against anyone.

## Building from source

Requirements: CMake 3.22+, Ninja, and Clang 18 with libc++ (Linux) or Clang-cl (Windows).

```bash
cmake --preset linux      # or: cmake --preset windows
cmake --build --preset linux
```

Run the unit tests (no Endstone download needed):

```bash
cmake --preset tests && cmake --build --preset tests && ctest --preset tests
```

On Linux you can also run them with AddressSanitizer and UBSan, which catch memory errors and undefined behavior:
`cmake --preset tests-asan && cmake --build --preset tests-asan && ctest --preset tests-asan`.

## Contributing

Contributions are welcome. Read [CONTRIBUTING.md](.github/CONTRIBUTING.md) first, and follow the
[Code of Conduct](.github/CODE_OF_CONDUCT.md). Report security problems as described in [SECURITY.md](.github/SECURITY.md).

## License

[MIT](LICENSE)
