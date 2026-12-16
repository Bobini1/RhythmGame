"""Use staged project sources with the compiler settings from a local build."""

from collections import defaultdict
import json
import os
from pathlib import Path
import re
import sys


FOLDERS = ("src", "RhythmGameQml", "test")


def visual_studio_database(root, build, snapshot):
    # Visual Studio generators don't export compile_commands.json. Use CMake's
    # file API for the same per-source includes and definitions as the build.
    reply = build / ".cmake/api/v1/reply"
    index = max(reply.glob("index-*.json"), default=None)
    if not index:
        sys.exit(f"No compilation database or CMake file API in {build}. See DEV_ENGINE.md.")

    def read(name):
        return json.loads((reply / name).read_text(encoding="utf-8"))

    objects = {o["kind"]: o["jsonFile"] for o in read(index.name)["objects"]}
    if not {"codemodel", "toolchains"} <= objects.keys():
        sys.exit("Request codemodel-v2 and toolchains-v1 and reconfigure. See DEV_ENGINE.md.")
    model = read(objects["codemodel"])
    toolchains = read(objects["toolchains"])["toolchains"]
    compiler = next((t["compiler"] for t in toolchains if t["language"] == "CXX"), {})
    if Path(model["paths"]["source"]) != root or compiler.get("id") != "MSVC":
        sys.exit(f"Expected an MSVC build of {root} or a compile_commands.json in {build}")
    version = ".".join(compiler["version"].split(".")[:2])
    release = next((c for c in model["configurations"] if c["name"] == "Release"), None)
    if not release:
        sys.exit(f"Configure a Release build in {build} for the clang-tidy hook")
    entries = []
    for ref in release["targets"]:
        target = read(ref["jsonFile"])
        for source in target.get("sources", []):
            path = Path(source["path"])
            if (path.suffix != ".cpp" or path.parts[0] not in FOLDERS
                    or "compileGroupIndex" not in source):
                continue
            group = target["compileGroups"][source["compileGroupIndex"]]
            flags = [
                "clang++", "-std=c++" + group["languageStandard"]["standard"],
                "-fms-compatibility-version=" + version, "-D_MT", "-D_DLL", "-DNDEBUG",
            ]
            flags.extend("-D" + d["define"] for d in group.get("defines", []))
            for inc in group.get("includes", []):
                flags.extend(["-isystem" if inc.get("isSystem") else "-I", inc["path"]])
            file = str(root / path)
            entries.append({"file": file, "directory": str(root), "arguments": flags + [file]})
    database = snapshot / "compile_commands.json"
    database.write_text(json.dumps(entries), encoding="utf-8")
    return database


def project_files(tree):
    return {f.relative_to(tree) for folder in FOLDERS
            for f in (tree / folder).rglob("*") if f.is_file()}


def staged_overlay(root, snapshot, files):
    entries = [{"type": "file", "name": (root / f).as_posix(),
                "external-contents": (snapshot / f).as_posix()} for f in files]
    # A missing mapping falls through to the working tree. Mask worktree-only
    # files as empty directories so Clang can't include them as headers.
    for path in project_files(root) - files:
        entries.append({"type": "directory", "name": (root / path).as_posix(), "contents": []})
    overlay = {"version": 0, "use-external-names": False, "roots": entries}
    file = snapshot / "overlay.json"
    file.write_text(json.dumps(overlay), encoding="utf-8")
    return file


def include_users(snapshot, files):
    users = defaultdict(set)
    include = re.compile(r'^\s*#\s*include\s*["<]([^">]+)', re.MULTILINE)
    search = [Path(folder) for folder in FOLDERS] + [Path("RhythmGameQml/Lr2")]
    for file in files:
        if file.suffix not in (".cpp", ".h", ".hpp"):
            continue
        text = (snapshot / file).read_text(encoding="utf-8")
        for name in include.findall(text):
            for base in (file.parent, *search):
                if base / name in files:
                    users[base / name].add(file)
                    break
    return users


def select_sources(root, sources, changes, files):
    changed = {Path(os.fsdecode(f)) for f in changes.read_bytes().split(b"\0") if f}
    units = {s.relative_to(root) for s in sources}
    selected = {f for f in changed if f.suffix == ".cpp"}
    if selected - units:
        missing = ", ".join(map(str, sorted(selected - units)))
        sys.exit(f"No compile command for {missing}. Check the CMake sources and reconfigure.")
    if changed & {Path(".clang-tidy"), Path("tools/requirements-tidy.txt")}:
        return sources

    # Check each header in its own implementation or the nearest including source.
    headers = changed - selected
    users = include_users(changes.parent, files) if headers else {}
    for header in sorted(headers):
        layer = {header}
        seen = set()
        while layer and not (layer & units):
            seen.update(layer)
            layer = {user for f in layer for user in users[f]} - seen
        candidates = layer & units
        if not candidates:
            sys.exit(f"No compilation unit includes {header}. Check the build and includes.")
        companion = header.with_suffix(".cpp")
        if companion in candidates:
            selected.add(companion)
        elif not (candidates & selected):
            selected.add(min(candidates))
    return {root / f for f in selected}
