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

Early development. The log engine (chunk-bucketed write buffer, SQLite storage, query parser) is built and unit
tested; it is not connected to the server yet, so the plugin does not log anything or add commands in this version.

## Commands

_None yet. A `/bp` command family (`inspect`, `lookup`, `rollback`, `restore`, `undo`, `purge`, `status`) comes next._

## Permissions

_None yet._

## Configuration

_No configuration file yet. Every option will be documented here when it is added. Features that depend on Endstone
APIs that do not exist yet (container item changes and similar) will sit under an `experimental` section, off by
default._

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
