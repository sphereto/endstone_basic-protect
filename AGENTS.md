# AGENTS.md

Instructions for AI coding agents working on **basic-protect**: CoreProtect-style block, mob and player action logging with fast rollback for Endstone Bedrock servers
Endstone C++ plugin, targeting Endstone v0.11.18. These project rules come first and take priority;
the Endstone API guide for agents follows at the bottom.

## Commands

| Task | Command |
|------|---------|
| Unit tests (no Endstone download) | `cmake --preset tests && cmake --build --preset tests && ctest --preset tests` |
| Unit tests with sanitizers (Linux) | `cmake --preset tests-asan && cmake --build --preset tests-asan && ctest --preset tests-asan` |
| Run one test | `build/tests/packages/basic-protect-core/tests/basic_protect_tests <part of the test name>` (path differs on Windows) |
| Format | `clang-format-18 -i $(git ls-files '*.h' '*.cpp')` (CI checks with clang-format 18) |
| Format check + tests | `python scripts/validate.py` |
| Build plugin (this OS) | `python scripts/build.py` |
| Build plugin (Linux) | `cmake --preset linux && cmake --build --preset linux` |
| Build plugin (Windows) | `cmake --preset windows && cmake --build --preset windows` |

## Layout

```
packages/basic-protect-core/       logic and data, no Endstone
  src/<feature>/              headers beside their sources
  tests/<feature>/            test_*.cpp
packages/basic-protect-plugin/     the Endstone plugin
  src/plugin.h, plugin.cpp    lifecycle, ENDSTONE_PLUGIN metadata, command routing
  src/<feature>/              commands and listeners of a feature
docs/                         architecture and development notes
scripts/                      build.py, validate.py
```

**The folder names the project or feature, the file names the responsibility.**

- Group by feature (`home/`, `teleport/`), never by kind (`commands/`, `listeners/`, `utils/`). A feature uses the same
  folder name in both packages.
- A folder appears when it has a real file to hold.
- Add a package (`packages/basic-protect-<responsibility>/`) only for a real boundary, for example an API that another
  plugin depends on. A new feature is a folder, not a package.
- The core package has no Endstone include path, so including the SDK there fails the plugin build.

Every `src/**/*.cpp` and `tests/**/test_*.cpp` is built automatically: add a file and re-run cmake.

**Starter example.** `greeting` and the `/basic_protect` command exist to show the structure and make the first build
pass. When implementing the first real feature, replace them: delete the three `greeting/` folders, the
`greeting_command_` member, the example command, permission and README rows, and every `starter-example` marker.
Do not copy the example into the real feature.

## How to structure code

- **One clear responsibility per file**, not one function per file. Keep closely related code together (a type with
  its helpers, a command with its private functions). A 300-line file with one purpose is better than six
  20-line files that must be read together.
- **Add a file, class or abstraction only when it earns its place:** a second independent reason to change, logic
  that deserves a test without the server, or a file that has become hard to follow. A small plugin does not need
  stores, services, factories and interfaces. Extract an interface only when there are two real implementations or
  a test needs a fake.
- **Keep Endstone-free logic separate** (a file that includes no Endstone header) so it can be unit tested without a
  server. Entry point and event or command code call into it.
- `plugin.cpp` only starts, stops, registers and routes. Each command or listener goes in its feature folder.
- **Never refactor unrelated code** while implementing a request. Preserve the existing structure and behavior
  unless a demonstrated problem requires changing it, and say why.

## Naming and style

| What | Convention | Example |
|------|------------|---------|
| Repo and package folders | kebab-case, project name first | `basic-protect-core` |
| Feature folders | lowercase snake_case | `home/` |
| Files | lowercase snake_case, `.h` / `.cpp` | `home_store.cpp` |
| Classes | PascalCase; the entry point is `<Plugin>Plugin` | `HomeStore` |
| Namespace | `basic_protect`, closed with `// namespace basic_protect` | |
| Functions, methods | camelCase, like the Endstone API | `forPlayer` |
| Variables, parameters | snake_case; private members end with `_` | `player_name`, `text_` |
| Constants | `constexpr`, `kPascalCase` | `kMaxHomes` |
| Includes | own header first, then ours `"feature/x.h"`, then `<endstone/...>`, then `<std>` | |

Names say what the code does: `home_store`, `teleport_cooldown`, `sethome_command`. Avoid vague names (`utils`,
`helpers`, `common`, `misc`, `manager`, `base`, `core`). `core` is only used as a package suffix.

Include the specific Endstone header you use (`<endstone/player.h>`), never `<endstone/endstone.hpp>`, and do not
forward-declare Endstone types. Every header must compile on its own (include what it uses, with `#pragma once`).
Do not mark the entry class `final`: `ENDSTONE_PLUGIN` derives from it.

## C++ practice (use judgment, keep it simple)

- **Prefer plain values and members.** Use `std::unique_ptr` only when ownership must be dynamic (created later, such
  as in `onEnable`, optional, or polymorphic). Never use raw `new`/`delete`. Use `std::shared_ptr` only for genuinely
  shared ownership; `Scheduler::runTask` returns a `std::shared_ptr<Task>` and `Server::getPlayer(UUID)` returns a raw `Player *`.
- **Lifetimes.** Do not store `Player &` or `Player *` beyond the current event or command call: the player can
  leave. Store the player's UUID (`getUniqueId()`) and look the player up again with `getServer().getPlayer(uuid)`,
  which returns `nullptr` when they are offline. Check pointers that can be null (`asPlayer()`, lookups) before use.
- **Parameters.** Pass small types by value, large read-only types by `const &`, text you only read as
  `std::string_view`. Mark things `const` unless they must change. Use `[[nodiscard]]` on results that must not be
  ignored.
- **Resources and RAII.** Files, locks and other resources belong to objects that release them in their destructor.
  Never leave cleanup to a "remember to call close" step.
- **Errors.** Treat player input and files on disk as untrusted: validate them and report problems to the sender in
  plain words. Never let an exception escape from an event handler or command; catch where something can fail
  (parsing, file I/O) and recover or log. Use `std::optional` for "maybe no value" and a small result struct (value or error
  message) for operations that can fail for a reason worth reporting. Do not use exceptions for normal control flow.
- **Undefined behavior.** No out-of-range indexing, signed overflow, dangling references or uninitialized values.
  Initialize members. Prefer `at()` or an explicit bounds check on data that comes from outside. Run the sanitizer
  preset after changing logic that handles memory, containers or parsing.
- **Global mutable state.** Avoid it. Plugin state lives in the plugin object or objects it owns, and is passed to code
  that needs it.
- **Standard library first** (`std::vector`, `std::string`, `std::unordered_map`, `<algorithm>`, `<chrono>`). Add
  a third-party dependency only for a concrete need, and tell the maintainer what it costs (build time, license,
  updates).
- **Warnings.** Code must build warning-free. Fix the cause; do not silence a warning without a reason in a comment.

## Performance

Plugin code runs on the server's main thread, so every handler adds to tick time. Think about how often code runs:

- **Frequently executed code** (`PlayerMoveEvent`, block and actor events, per-tick tasks) should return early on the
  cheapest check and avoid allocation, logging and file or network I/O.
- Choose a data structure for how it is actually used (lookups by player UUID suggest a hash map; small fixed lists
  are fine as a `std::vector`). Do not add caches, pools or custom containers without a measured need.
- **Slow work** (disk, database, HTTP, large loops) must not run inside an event handler or command. Move it to the
  scheduler.
- **Threading rule:** `runTaskAsync` and its variants run off the main thread, and the Endstone API reference says
  asynchronous tasks must never access any Endstone API. In an async task do only the slow work on plain data, then
  hand the result back with a normal (synchronous) task before touching players, the world or the server.
- Do not trade correctness or readability for tiny gains. Measure or profile a suspected bottleneck first, say what you
  measured, and keep the simple version unless the measurement justifies more.

## Rules

1. **Look before you change.** Read the code you will touch and its callers, and check `CHANGELOG.md` and the tests
   for existing behavior. Make the smallest complete change that implements the request. Look up every Endstone API you use in the docs or
   headers of the pinned version (see "Looking up the Endstone API"); never rely on a remembered signature.
2. **Plan in proportion.** For a small, clear change, just do it. For a non-trivial one (new feature, new file,
   changed behavior, data format, dependency), first write a short plan: files to change, new commands,
   permissions, config keys. If a design choice affects future maintenance, name the alternatives in one or two
   sentences and say why you chose one. Decide technical details yourself from the repository and requirements. Ask
   only when information you cannot find (what the feature should do) is missing.
3. **Every new command needs all of:** its dispatch in `onCommand` (or its own file when it grows), the `command(...)`
   and `permission(...)` entries in the `ENDSTONE_PLUGIN` block in `packages/basic-protect-plugin/src/plugin.cpp`, a row in the README commands
   and permissions tables, a clear error or usage message for bad input, and a test for any logic.
4. **Tests.** Add or update tests for meaningful behavior, edge cases and bugs you fix (empty input, limits, invalid
   data, backward compatibility). Do not test trivial getters. Unit tests cover Endstone-free logic only; behavior
   that needs the server is checked in-game by the maintainer.
5. **Never block the server thread** (see Performance).
6. **Changelog.** Add a line under `## [Unreleased]` in `CHANGELOG.md` for every user-facing change, written for
   server owners. Release notes are copied from that section.
7. **Saved data and config are a compatibility promise.** Do not change a file format, config key or command syntax in
   a way that breaks existing servers without a migration or an explicit major-version decision. See "Release
   safety" below.
8. **Do not edit release plumbing.** Never change the version in `CMakeLists.txt` or move the `[Unreleased]`
   heading; the Release workflow does both. If you change the `project(...)` line, update the version `sed` in
   `.github/workflows/release.yml` to match. The built file is named `endstone_basic_protect-v<version>.so`/`.dll` from
   that same version (`OUTPUT_NAME` in the plugin package's `CMakeLists.txt`); keep the `endstone_` prefix and the version in the name.
9. **Pinned versions.** `ENDSTONE_VERSION` in `CMakeLists.txt` is pinned on purpose. Do not upgrade it, or change the
   supported Endstone version, to work around an unrelated problem. Bump it only when asked, after reading the
   Endstone changelog.
10. Commit messages: short, imperative, one change each (for example `Add sethome command`).

## Release safety (apply what the plugin actually has)

- **Config and player data:** validate everything read from disk; fall back to defaults with a clear log message for
  invalid values; write files by saving to a temporary file and renaming it so a crash cannot leave half a file; store
  a format version number in any persistent file so later versions can migrate it; never delete or overwrite data you
  cannot parse (keep a copy).
- **Compatibility:** do not rename commands, permissions or config keys in a minor release. Document what changed in
  the changelog under Changed or Removed.
- **Messages:** commands tell the player what happened or how to fix their input; console and player senders are both
  handled.
- Compiling is necessary but proves nothing about a release being safe.

## Looking up the Endstone API

No offline reference is bundled in this repo. Do not guess API names and do not read whole docs.

1. Fetch the headers of the pinned tag outside this repo:
   `git clone --depth 1 --branch v0.11.18 https://github.com/EndstoneMC/endstone /tmp/endstone-src`
2. Find the class with `grep -ril <word> /tmp/endstone-src/include/endstone | head`, then open only that header.
3. Guides: https://endstone.dev/latest/. If it is documented nowhere, say so instead of inventing it.

## Verification: say exactly what you know

Report claims at the level you actually reached, and never write "works" for something that only looks plausible:

| Level | Meaning | How to claim it |
|-------|---------|-----------------|
| **Declared** | The API exists in the docs or headers of the pinned Endstone tag. | "Declared in `<file>` for v0.11.18." |
| **Compiled** | The plugin built against the pinned dependency. | Say which preset and that it built. |
| **Tested** | Unit tests exercised the logic. | Name the tests; they cover Endstone-free logic only. |
| **Verified in-game** | Someone ran it on a real server. | Only the maintainer can claim this. |
| **Assumed** | None of the above. | List it explicitly under "not verified". |

If a step cannot run (no network, no clang, no server), say which step and why. Never imply it passed.

## Definition of done

Work through these in order and report each honestly:

1. Request understood and existing code inspected; the smallest complete change made.
2. Tests added or updated for meaningful behavior and edge cases.
3. Unit tests pass (also with `tests-asan` on Linux when logic handles memory, containers or parsing).
4. `clang-format-18` reports no changes.
5. The plugin builds with the `linux` preset (or `windows`) against the pinned Endstone version.
6. No regressions: the existing tests still pass and existing commands, config and saved data still behave the same.
7. `CHANGELOG.md`, the README tables and this file are updated where behavior, config or layout changed.

## Completion summary (write it for a C++ beginner)

End non-trivial work with a short plain-English summary: **what changed**, **why**, **new dependencies or
maintenance cost** (or "none"), **checks run and whether they passed**, and **what is not verified** (including what
the maintainer should try in-game). Explain any C++ concept that mattered to a decision in a sentence or two. Do not
explain ordinary code line by line unless asked.

---

# Endstone C++ Plugin Development Guide

> Adapted from the official EndstoneMC `cpp-example-plugin` template (MIT). Check https://endstone.dev/latest/ for API changes.

> **Style note:** the samples below are minimal single-file illustrations that put bodies in headers and include `<endstone/endstone.hpp>`. In this repo follow the project rules above instead: headers declare, `.cpp` files define, include the specific Endstone header, and keep code in the `basic_protect` namespace. The API facts (methods, events, permission defaults) stay valid.

This file helps AI coding agents understand how to build Endstone plugins in C++.

Endstone is a plugin framework for Minecraft Bedrock Dedicated Server (BDS). C++ plugins
are compiled to shared libraries (.dll on Windows, .so on Linux) placed in the server's
`plugins/` folder.

Docs: https://endstone.dev/latest/

## Plugin Class

Every plugin extends `endstone::Plugin` and is registered with the `ENDSTONE_PLUGIN` macro:

```cpp
#include <endstone/endstone.hpp>

class MyPlugin : public endstone::Plugin {
public:
    void onEnable() override {
        getLogger().info("Plugin enabled!");
    }

    void onDisable() override {
        getLogger().info("Plugin disabled!");
    }
};
```

Lifecycle methods (all optional, virtual overrides):
- `onLoad()` -- called when the plugin is loaded (before enable, rarely needed)
- `onEnable()` -- called when the plugin is enabled (register events, setup here)
- `onDisable()` -- called when the plugin is disabled (cleanup here)

Key members available via `this`:
- `getLogger()` -- plugin logger
- `getServer()` -- the Server instance
- `getCommand(name)` -- get a registered command

## Plugin Metadata (ENDSTONE_PLUGIN macro)

Declared in a .cpp file:

```cpp
#include "plugin.h"

// MY_PLUGIN_VERSION is defined in version.h, generated by CMake from project(... VERSION ...)
ENDSTONE_PLUGIN("my_plugin", MY_PLUGIN_VERSION, MyPlugin)
{
    prefix = "MyPlugin";
    description = "My Endstone plugin";
    website = "https://github.com/me/my-plugin";
    authors = {"Author Name"};

    command("hello")
        .description("Send a greeting")
        .usages("/hello")
        .permissions("my_plugin.command.hello");

    permission("my_plugin.command.hello")
        .description("Allow users to use the /hello command.")
        .default_(endstone::PermissionDefault::True);
}
```

## Commands

Commands are declared in the ENDSTONE_PLUGIN block and handled via `onCommand`:

```cpp
bool onCommand(endstone::CommandSender &sender, const endstone::Command &command,
               const std::vector<std::string> &args) override
{
    if (command.getName() == "hello") {
        // Use dynamic_cast to check the sender type
        if (auto *player = dynamic_cast<endstone::Player *>(&sender)) {
            player->sendMessage("Hello, {}!", player->getName());
        }
        else if (dynamic_cast<endstone::ConsoleCommandSender *>(&sender)) {
            getLogger().info("Hello from the console!");
        }
        return true;
    }
    return false;
}
```

### Command Parameter Types

Parameters in `usages` use the syntax `<name: type>` (mandatory) or `[name: type]` (optional).

Built-in types: `int`, `float`, `bool`, `str`, `message`, `json`, `target`, `block_pos`, `pos`,
`block`, `block_states`, `entity_type`.

### Permission Defaults

- `endstone::PermissionDefault::True` -- everyone
- `endstone::PermissionDefault::False` -- no one (must be granted)
- `endstone::PermissionDefault::Operator` -- operators only (default)
- `endstone::PermissionDefault::NotOperator` -- non-operators only
- `endstone::PermissionDefault::Console` -- console only

## Events

Register event handlers in `onEnable`. Handlers are member functions on any class:

```cpp
#include <endstone/endstone.hpp>

class MyListener {
public:
    explicit MyListener(endstone::Plugin &plugin) : plugin_(plugin) {}

    void onPlayerJoin(endstone::PlayerJoinEvent &event)
    {
        auto &player = event.getPlayer();
        event.setJoinMessage(endstone::ColorFormat::Yellow + player.getName() + " joined");
        plugin_.getLogger().info("{} joined from {}", player.getName(), player.getAddress().toString());
    }

    void onPlayerQuit(endstone::PlayerQuitEvent &event)
    {
        event.setQuitMessage(endstone::ColorFormat::Yellow + event.getPlayer().getName() + " left");
    }

private:
    endstone::Plugin &plugin_;
};
```

Register in `onEnable`:

```cpp
void onEnable() override
{
    listener_ = std::make_unique<MyListener>(*this);
    registerEvent(&MyListener::onPlayerJoin, *listener_, endstone::EventPriority::High);
    registerEvent(&MyListener::onPlayerQuit, *listener_);
}
```

### Event Priorities

Priorities (lowest runs first): `Lowest`, `Low`, `Normal` (default), `High`, `Highest`, `Monitor`.

### Common Events

Player: `PlayerJoinEvent`, `PlayerQuitEvent`, `PlayerChatEvent`, `PlayerCommandEvent`,
`PlayerInteractEvent`, `PlayerDeathEvent`, `PlayerMoveEvent`, `PlayerTeleportEvent`.

Block: `BlockBreakEvent`, `BlockPlaceEvent`, `BlockExplodeEvent`.

Actor: `ActorSpawnEvent`, `ActorDeathEvent`, `ActorDamageEvent`.

Server: `ServerLoadEvent`, `ServerListPingEvent`, `ServerCommandEvent`.

Packet: `PacketReceiveEvent`, `PacketSendEvent` (for low-level protocol access).

## Color Formatting

```cpp
#include <endstone/endstone.hpp>

auto msg = endstone::ColorFormat::Green + "Success! " + endstone::ColorFormat::Reset + "Normal text.";
```

Common codes: `Black`, `DarkBlue`, `DarkGreen`, `DarkAqua`, `DarkRed`, `DarkPurple`,
`Gold`, `Gray`, `DarkGray`, `Blue`, `Green`, `Aqua`, `Red`, `LightPurple`, `Yellow`,
`White`, `Bold`, `Italic`, `Obfuscated`, `Reset`.

Always end colored text with `ColorFormat::Reset`.

## Player Methods

```cpp
player->sendMessage("text");            // Chat message
player->sendPopup("text");              // Popup on screen
player->sendTip("text");                // Tip at top
player->sendTitle("title", "sub");      // Title screen
player->sendToast("title", "body");     // Toast notification
player->kick("reason");                 // Kick from server
player->performCommand("say hi");       // Execute command as player
player->teleport(location);             // Teleport
```
