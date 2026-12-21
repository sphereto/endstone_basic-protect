# Contributing to basic-protect

Thanks for helping out! This guide covers the workflow. Please also read the
[Code of Conduct](CODE_OF_CONDUCT.md).

## Development setup

You need CMake 3.22+, Ninja and `clang-format` 18. To build the plugin itself you also need Clang 18
with libc++ (Linux) or Clang-cl (Windows).

```bash
git clone https://github.com/Sphereto/endstone_basic-protect.git
cd basic-protect
cmake --preset tests && cmake --build --preset tests && ctest --preset tests   # fast, no Endstone download
cmake --preset linux && cmake --build --preset linux                           # full plugin build
```

## Making a change

1. Create a branch from `main`.
2. Give each file one clear responsibility and name it after what it does. Put it in its feature folder. Logic that does
   not need the Endstone API goes in `packages/basic-protect-core`, with tests in its `tests/` folder; commands and events
   go in `packages/basic-protect-plugin`.
3. Format your code: `clang-format-18 -i $(git ls-files '*.h' '*.cpp')`.
4. Add an entry under `## [Unreleased]` in `CHANGELOG.md`. CI requires this for source changes; use the
   `skip-changelog` label for changes users will not notice.
5. Update the README tables if you changed commands, permissions or configuration.
6. Open a pull request. Describe what changed and how you tried it in-game.

CI runs the format check, unit tests (Linux, with sanitizers, and Windows) and the plugin builds. Every run uploads the built
binaries as artifacts, so you can try a branch on a test server without building locally.

## Code style

- Files are lowercase snake_case. A header normally has a source with the same base name.
- Name files after what they do (`home_store`, `teleport_cooldown`). The entry point is `plugin.cpp`
  (`basic_protect.cpp`). Avoid vague names such as `utils`, `helpers` or `manager`.
- Do not add files, classes or abstractions without a concrete need.
- Include the specific Endstone header you need (`<endstone/player.h>`), not `<endstone/endstone.hpp>`.
- Functions and methods in camelCase, variables in snake_case, private members end with `_`, constants are `kPascalCase`.
- Plugin code runs on the server thread: keep event handlers cheap and move slow work to the scheduler. Code
  running in an asynchronous scheduler task must never call the Endstone API.

## Releasing (maintainers)

Releases are one click: **Actions → Release → Run workflow**, then enter the version (for example `0.2.0`).
Tick **dry run** first to preview the notes. The release notes come from the `[Unreleased]` section of
`CHANGELOG.md`, so keep that section accurate.

## Reporting issues

Use [GitHub Issues](https://github.com/Sphereto/endstone_basic-protect/issues). For security problems see [SECURITY.md](SECURITY.md).
