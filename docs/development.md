# Development

| Task | Command |
|------|---------|
| Run the checks | `python scripts/validate.py` |
| Build | `python scripts/build.py` |

Requires CMake 3.22+. Building the plugin also needs Ninja and, on Linux, Clang 18 with libc++.

Coding and naming rules are in [AGENTS.md](../AGENTS.md). The layout is explained in [architecture.md](architecture.md).
