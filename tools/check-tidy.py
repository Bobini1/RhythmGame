"""Check only project translation units from CMake's compilation database."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path)
    parser.add_argument("-j", type=int, default=2)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    pin = Path(__file__).with_name("requirements-tidy.txt")
    version = pin.read_text().strip().split("==")[1]
    try:
        actual = subprocess.check_output(["clang-tidy", "--version"], text=True)
    except FileNotFoundError:
        actual = ""
    if not re.search(r"\bversion " + re.escape(version) + r"\b", actual):
        sys.exit(f"Install clang-tidy {version} with python -m pip install -r {pin}")

    database = args.build_dir / "compile_commands.json"
    if not database.exists():
        sys.exit("Configure with Ninja or Makefiles and CMAKE_EXPORT_COMPILE_COMMANDS=ON")
    sources = set()
    for entry in json.loads(database.read_text(encoding="utf-8")):
        path = (Path(entry["directory"]) / entry["file"]).resolve()
        if path.suffix == ".cpp" and any(
            root / folder in path.parents for folder in ("src", "RhythmGameQml", "test")
        ):
            sources.add(path)
    if not sources:
        sys.exit("No project translation units found")

    def check(path):
        command = [
            "clang-tidy", "-p", args.build_dir, "--quiet", "--warnings-as-errors=*",
            # GCC coverage uses this flag to keep uncalled functions in LCOV.
            "--removed-arg=-fkeep-static-functions",
            # Boost.PFR 1.92 selects C++26 bindings in Clang 22's C++23 mode.
            # Its std::forward_like call fails with libstdc++ 14.
            "--extra-arg=-DBOOST_PFR_USE_CPP26=0", path,
        ]
        result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            sys.stdout.buffer.write(result.stdout)
            sys.stdout.flush()
        return result.returncode

    print(f"Checking {len(sources)} translation units with clang-tidy {version}", flush=True)
    with ThreadPoolExecutor(max_workers=args.j) as workers:
        failures = sum(code != 0 for code in workers.map(check, sorted(sources)))
    if failures:
        sys.exit(f"clang-tidy failed for {failures} translation units")


if __name__ == "__main__":
    main()
