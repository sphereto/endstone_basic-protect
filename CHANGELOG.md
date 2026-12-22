# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Players' block breaks and placements are now logged (block type and exact block states, position, dimension, time).
- `/bp lookup <filters>` searches the log (`u:` `t:` `r:` `a:` `i:` `e:` `d:`), `/bp inspect` shows a block's history on
  click, `/bp status` shows the log's counters, `/bp help` lists them. All are operator-only by default.
- `/bp rollback`, `/bp restore`, `/bp confirm` and `/bp undo`: put block changes back (or redo them) a few blocks per
  tick, restoring exact block states, with confirmation for big operations and an undo that restores what was really
  in the world. Containers' contents and sign text are not restored.
- More log sources: blocks destroyed by explosions (cause `#tnt`, `#creeper`, ...), mobs killed by players, and
  players joining and leaving. Mob deaths from other causes, mob spawns, and item drops and pickups are built in but off
  by default. Explosion damage can be rolled back like any block change.
- `config.toml`: choose what is logged, ignore players, blocks, mobs or dimensions, set storage, lookup and rollback
  limits, and delete old records automatically (`retention_days`). `/bp reload` applies changes.
- Experimental, off by default: note the nearest player as a likely cause of an explosion.
- A log database from an earlier build is upgraded automatically.
- Initial plugin setup.
- Log engine groundwork (no commands or logging yet): a write buffer that groups events by chunk, a SQLite log database
  (WAL mode, versioned format, indexed by position and actor), and the filter syntax for future commands
  (`u:` `t:` `r:` `a:` `i:` `e:` `d:`).
