# Verification status

What has been checked, and what only a real Bedrock server can confirm. Update this file as items are tried.

## Checked without a server

| Check | Result |
|-------|--------|
| Unit tests of the log engine (buffer, names, block states, query parser, SQLite store, record formatting, rollback planner) | pass, also with ASan + UBSan |
| End-to-end rollback logic against a pretend world (log, search, plan, apply, mark, restore) | pass |
| Plugin builds against Endstone v0.11.18 (`linux` preset, Clang 18 + libc++, `-Werror`) | builds |
| Every Endstone API the plugin calls exists in the v0.11.18 headers | declared |

## Not yet tried in game (maintainer checklist)

Mark each line when you have seen it work on a real server.

- [ ] Plugin loads; the server log shows "Log database ready".
- [ ] Break and place a few blocks as a player, wait 5 seconds, run `/bp status`: "Written since start" counts them.
- [ ] `/bp lookup u:<you> t:10m` lists them, newest first, with the right coordinates and dimension.
- [ ] Block states are right: place a stair or a door facing different directions; the stored state differs (visible
      after rollback is added; for now check that nothing errors).
- [ ] `/bp inspect`: left-click a block shows its history and does **not** break it; right-click shows the spot next to
      it and does **not** place a block. Check both survival and creative.
- [ ] Inspecting does not add entries to the log.
- [ ] A block another plugin refused to let break is not logged.
- [ ] `/bp lookup` with quotes: `u:"Name With Space"` works for a gamertag with a space.
- [ ] Non-operator players cannot use any `/bp` subcommand; granting only `basic_protect.command.lookup` allows only that.
- [ ] Stop the server with records still waiting: after restart they are in the database (`/bp status` total).
- [ ] Nether and End: placing and breaking there is logged with the right dimension.
- [ ] Console: `/bp lookup u:<name>` works; `/bp lookup r:5` explains that a radius needs a position.
- [ ] Big breaks (TNT is not logged yet; use a large `/fill` or worldedit-style plugin) do not stall the server.

### Rollback (the riskiest part: it writes to the world, so try it on a test world first)

- [ ] `/bp rollback u:<you> t:10m` after breaking and placing some blocks puts everything back as it was.
- [ ] Block states survive: rolling back a broken stair, log or slab restores the same direction and half.
- [ ] `/bp restore` with the same filters redoes it; `/bp lookup` shows `[rolled back]` on the entries in between.
- [ ] `/bp undo` after a rollback puts the blocks back as they were right before it. After a restore, same.
- [ ] A big operation (2,000+ entries; use a large `/fill` first) shows the summary and waits for `/bp confirm`; it
      expires after 30 seconds; another player cannot confirm it.
- [ ] A rollback of ~100,000 blocks does not drop the server's tick rate noticeably (watch for lag), and progress lines
      appear about every 3 seconds.
- [ ] Rolling back an area while you stand far away: blocks in unloaded chunks are reported as skipped, and running the
      command again near them finishes them.
- [ ] Rolling back or restoring does not add new entries to the log (the writes are not logged as player actions).
- [ ] Nether and End rollbacks work.
- [ ] Two admins: the second one gets "already running" while the first operation is still going.
- [ ] Restarting the server in the middle of a rollback, then running it again, finishes the job without trouble.
- [ ] A chest rolled back comes back empty (known limitation, documented), and nothing crashes.

### Other log sources

- [ ] Blow up a TNT block and a creeper near a few blocks: `/bp lookup a:explode t:5m r:20` lists the destroyed blocks
      with the causes `#tnt` and `#creeper`, and `/bp rollback a:explode t:5m r:20` puts them back.
- [ ] Kill a zombie with a sword and with a bow: both show as `mob-kill` by your name. A zombie that burns in daylight
      is not logged.
- [ ] Join and leave: `/bp lookup u:<you> a:session` shows both, with your position.
- [ ] `/bp status` shows no growth in "Event errors" while all of the above happens.
- [ ] Items and spawns stay off: dropping and picking up items, and mobs spawning, create no log entries.

### Config and the experimental guess

- [ ] First start writes `config.toml`; editing `filters.ignore_blocks` and `/bp reload` takes effect at once.
- [ ] Changing `logging.mob_spawns` and reloading says a restart is needed, and it is off until then.
- [ ] A typo in an option gives a warning; a broken file on reload changes nothing and names the line.
- [ ] With `item_drops` and `item_pickups` on, dropped and picked-up items are logged with the right type and amount.
- [ ] With the guess on: a TNT lit by hand and a creeper blast name you with a sensible distance; TNT fired by redstone
      with nobody near names no one.
- [ ] A database written by the previous build opens and its old entries are still there.
- [ ] `retention_days = 1` deletes only records older than a day.

## Assumed (no proof yet)

- `PlayerInteractEvent` left-click on a block is raised before the block starts to break in survival, and cancelling
  it together with `BlockBreakEvent` leaves the block intact.
- `BlockBreakEvent::getBlock()` still reports the old block when the handler runs.
- `Block::getData()` returns block states in a form that is stable between server restarts.
- `Chunk::getX()` and `getZ()` are chunk coordinates (block coordinate divided by 16), as `getLoadedChunks()` is used
  to decide whether a block can be written.
- `Block::setData(data, false)` does not raise `BlockBreakEvent` or `BlockPlaceEvent`, so rollbacks are not logged.
- `BlockData::getBlockStates()` lists all states of a block, so "already in the wanted state" detection is accurate.
- Writing a block into a chunk that unloaded since the check would do nothing; the applier checks and writes in the
  same tick to avoid this.
- The block list of an explosion event still holds intact blocks when the handler runs, and the actor of an explosion
  event reports its type (for example `minecraft:tnt`).
- `DamageSource::getActor()` is the player for kills with arrows and other projectiles.
- `ActorDeathEvent` fires for mobs killed by players and carries the damage source.
- Players are `Mob`s in Endstone, so the mob listeners skip actors of type `minecraft:player`.
- `Server::getOnlinePlayers()` and player locations are current when an explosion event is handled.
- A command's arguments after `lookup` arrive as separate words that can be rejoined with spaces.
