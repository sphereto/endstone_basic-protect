# SQLite (vendored)

SQLite amalgamation, version **3.46.0**, public domain (https://www.sqlite.org/copyright.html).

Files: `sqlite3.c`, `sqlite3.h`. They are unmodified copies of the amalgamation as shipped in the
`libsqlite3-sys` 0.30.1 crate. Do not edit them or run clang-format on them (`.clang-format-ignore` lists
`sqlite3.h`; `sqlite3.c` is not matched by the `*.h`/`*.cpp` format checks).

To update: replace both files with the amalgamation of the new version from https://www.sqlite.org/download.html,
update the version above, and run the unit tests (including `tests-asan`).

It is built as a separate static library, `basic_protect_sqlite`, in `packages/basic-protect-core/CMakeLists.txt`,
without this project's warning flags.
