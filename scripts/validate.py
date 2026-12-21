#!/usr/bin/env python3
"""Run the local checks before a pull request: formatting and unit tests."""

import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def run(command: list[str]) -> None:
    print("+", " ".join(command))
    if subprocess.run(command, cwd=ROOT).returncode != 0:
        sys.exit(1)


def main() -> None:
    formatter = shutil.which("clang-format-18") or shutil.which("clang-format")
    if formatter:
        sources = [str(p) for p in (ROOT / "packages").rglob("*") if p.suffix in {".h", ".cpp"}]
        run([formatter, "--dry-run", "--Werror", *sources])
    else:
        print("clang-format not found: skipping the format check (CI still runs it)")
    run(["cmake", "--preset", "tests"])
    run(["cmake", "--build", "--preset", "tests"])
    run(["ctest", "--preset", "tests"])


if __name__ == "__main__":
    main()
