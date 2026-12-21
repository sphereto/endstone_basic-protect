#!/usr/bin/env python3
"""Build the plugin for this operating system. The binary lands in build/linux or build/windows."""

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main() -> None:
    preset = "windows" if sys.platform == "win32" else "linux"
    for command in (["cmake", "--preset", preset], ["cmake", "--build", "--preset", preset]):
        if subprocess.run(command, cwd=ROOT).returncode != 0:
            sys.exit(1)


if __name__ == "__main__":
    main()
