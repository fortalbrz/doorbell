#!/usr/bin/env python3
"""Builds the sketch for the host, once per configuration, and runs every behaviour test.

usage: python test/run_tests.py [path/to/sketch.ino]

Requires a C++17 compiler: g++ on the PATH, or its full path in the CXX environment variable.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

TEST_DIR = Path(__file__).resolve().parent

VARIANTS = {
    "default": [],
    "debug": ["-DDEBUG_MODE=true"],
    "alarm": ["-DVARIANT_ALARM", "-DUSE_ALARM_TOPIC=true"],
    "no-tunes": ["-DVARIANT_NO_TUNES", "-DPLAY_TUNES=false"],
    "silent": ["-DVARIANT_SILENT", "-DUSE_BUZZER=false"],
    "anonymous": ["-DVARIANT_ANONYMOUS", '-DMQTT_USERNAME=""', '-DMQTT_PASSWORD=""'],
    "wiring-test": ["-DVARIANT_WIRING", "-DWIRING_TEST_MODE=true"],
}


def main() -> int:
    compiler = os.environ.get("CXX", "g++")
    env = dict(os.environ)
    if Path(compiler).parent != Path("."):
        # lets the compiler and the tests find the compiler's own runtime DLLs on Windows
        env["PATH"] = str(Path(compiler).parent) + os.pathsep + env["PATH"]
    sketch = ['-DSKETCH="%s"' % Path(sys.argv[1]).resolve().as_posix()] if len(sys.argv) > 1 else []

    passed = failed = 0
    with tempfile.TemporaryDirectory() as build_dir:
        for variant, flags in VARIANTS.items():
            binary = Path(build_dir) / (variant + ".exe")
            command = [compiler, "-std=c++17", "-Wall", "-Wextra", *flags, *sketch,
                       "-I", str(TEST_DIR / "fakes"), str(TEST_DIR / "test_doorbell.cpp"), "-o", str(binary)]
            if subprocess.run(command, env=env).returncode != 0:
                print(f"FAIL [{variant}] does not compile")
                failed += 1
                continue
            names = subprocess.run([str(binary)], env=env, capture_output=True, text=True).stdout.split()
            for name in names:
                result = subprocess.run([str(binary), name], env=env, capture_output=True, text=True, timeout=120)
                ok = result.returncode == 0
                passed, failed = passed + ok, failed + (not ok)
                print(f"{'ok  ' if ok else 'FAIL'} [{variant}] {name}")
                if not ok:
                    print(result.stdout, end="")
    print(f"\n{passed} passed, {failed} failed")
    return 1 if failed or not passed else 0


if __name__ == "__main__":
    sys.exit(main())
