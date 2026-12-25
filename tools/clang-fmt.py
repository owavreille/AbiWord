#!/usr/bin/env python3
"""Format C/C++ source files in-place using the repository .clang-format."""

import subprocess
import sys


def main(argv: list[str]) -> int:
    if len(argv) < 2:
        print(f"Usage: {argv[0]} <file> [<file> ...]", file=sys.stderr)
        return 1

    cmd = ["clang-format", "--style=file", "-i", *argv[1:]]
    result = subprocess.run(cmd, check=False)
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
