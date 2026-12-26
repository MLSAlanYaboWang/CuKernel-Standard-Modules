#!/usr/bin/env python3
"""Build CuKernel standard modules into fixed-base CuKM images.

The script is deliberately independent of CuKernel's build driver.  It reads
one module.json per module directory, compiles the listed sources against the
kernel SDK, links at the module's slot base, and asks CuKernel's cutool to
pack the ELF into a CuKM.  CuKernel's build.py then bundles the resulting
CuKMs into the embedded CuMB image.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SLOT_BASE = 0xFFFFFFFFD0000000
SLOT_SIZE = 8 * 1024 * 1024
MAX_SLOTS = 32

AARCH64_FLAGS = [
    "--target=aarch64-unknown-none-elf",
    "-std=c++20",
    "-O2",
    "-ffreestanding",
    "-nostdinc++",
    "-fno-exceptions",
    "-fno-rtti",
    "-fno-threadsafe-statics",
    "-fno-use-cxa-atexit",
    "-fno-stack-protector",
    "-fno-pic",
    "-fno-pie",
    "-fno-builtin",
    "-fno-asynchronous-unwind-tables",
    "-fno-unwind-tables",
    "-mgeneral-regs-only",
    "-mno-outline-atomics",
    "-Wall",
    "-Wextra",
    "-Wpedantic",
    "-Werror",
]


AMD64_FLAGS = [
    "--target=x86_64-unknown-none-elf",
    "-std=c++20",
    "-O2",
    "-ffreestanding",
    "-nostdinc++",
    "-fno-exceptions",
    "-fno-rtti",
    "-fno-threadsafe-statics",
    "-fno-use-cxa-atexit",
    "-fno-stack-protector",
    "-fno-pic",
    "-fno-pie",
    "-fno-builtin",
    "-fno-asynchronous-unwind-tables",
    "-fno-unwind-tables",
    "-mno-red-zone",
    "-mcmodel=kernel",
    "-mgeneral-regs-only",
    "-mno-mmx",
    "-mno-sse",
    "-mno-sse2",
    "-mno-avx",
    "-mno-avx2",
    "-mno-80387",
    "-Wall",
    "-Wextra",
    "-Wpedantic",
    "-Werror",
]


def find_tool(env: str, name: str, candidates: list[Path]) -> Path:
    override = os.environ.get(env)
    if override:
        path = Path(override)
        if path.exists():
            return path
        raise SystemExit(f"{env} points at a missing file: {path}")
    for candidate in candidates:
        if candidate.exists():
            return candidate
    found = shutil.which(name)
    if found:
        return Path(found)
    raise SystemExit(f"required tool not found: {name} (set {env})")


def run(arguments: list[str]) -> None:
    print("  " + " ".join(arguments))
    subprocess.run(arguments, check=True)


def load_modules(arch: str) -> list[dict]:
    modules = []
    for manifest_path in sorted((ROOT / "modules").glob("*/module.json")):
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        if arch not in manifest.get("arch", ["amd64"]):
            continue
        manifest["_directory"] = manifest_path.parent
        modules.append(manifest)
    return modules


def validate_modules(modules: list[dict], check_dependencies: bool) -> None:
    """Reject duplicate slots and dependency edges that point forward."""
    slots: dict[int, str] = {}
    names: dict[str, int] = {}
    for manifest in modules:
        name = manifest["name"]
        slot = int(manifest.get("slot", 0))
        if slot < 0 or slot >= MAX_SLOTS:
            raise SystemExit(f"{name}: slot {slot} outside 0..{MAX_SLOTS - 1}")
        if slot in slots:
            raise SystemExit(
                f"{name}: duplicate slot {slot} (already used by {slots[slot]})"
            )
        slots[slot] = name
        names[name] = slot
    if not check_dependencies:
        return
    for manifest in modules:
        name = manifest["name"]
        slot = int(manifest.get("slot", 0))
        for dependency in manifest.get("dependencies", []):
            if dependency not in names:
                raise SystemExit(f"{name}: missing dependency {dependency}")
            if names[dependency] >= slot:
                raise SystemExit(
                    f"{name}: dependency {dependency} (slot "
                    f"{names[dependency]}) must precede slot {slot}"
                )


def main() -> int:
    parser = argparse.ArgumentParser(description="Build CuKernel standard modules")
    parser.add_argument("--kernel", type=Path, default=ROOT.parent / "CuKernel")
    parser.add_argument("--sdk", type=Path)
    parser.add_argument("--out", type=Path, default=ROOT / "build")
    parser.add_argument("--arch", choices=["amd64", "aarch64"], default="amd64")
    parser.add_argument("--cutool", type=Path)
    parser.add_argument("--module", action="append", default=[])
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    kernel = args.kernel.resolve()
    sdk = (args.sdk or kernel / "sdk").resolve()
    cutool = (args.cutool or kernel / "tools" / "cutool" / "cutool.py").resolve()
    out = args.out.resolve()

    if not (sdk / "include" / "cu" / "abi.h").exists():
        raise SystemExit(f"SDK not found: {sdk}")
    if not cutool.exists():
        raise SystemExit(f"cutool not found: {cutool}")

    cxx = find_tool("CXX", "clang++", [Path(r"F:\LLVM\bin\clang++.exe")])
    ld = find_tool("LD", "ld.lld", [Path(r"F:\LLVM\bin\ld.lld.exe")])

    flags = AMD64_FLAGS if args.arch == "amd64" else AARCH64_FLAGS
    linker_script = sdk / "ld" / ("module.ld" if args.arch == "amd64"
                                  else "module-aarch64.ld")
    link_machine = "elf_x86_64" if args.arch == "amd64" else "aarch64elf"
    modules = load_modules(args.arch)
    if args.module:
        wanted = set(args.module)
        modules = [m for m in modules if m["name"] in wanted]
    if not modules:
        raise SystemExit("no modules selected")
    modules.sort(key=lambda manifest: int(manifest.get("slot", 0)))
    validate_modules(modules, check_dependencies=not args.module)

    include_flags = ["-I", str(sdk / "include"), "-I", str(ROOT / "include")]

    obj_root = out / "obj"
    modules_out = out / "modules"
    modules_out.mkdir(parents=True, exist_ok=True)
    lib_source = sdk / "src" / "cu_lib.cpp"
    entries = []

    for manifest in modules:
        name = manifest["name"]
        version = manifest.get("version", "0.0.0")
        slot = int(manifest.get("slot", 0))
        slot_base = SLOT_BASE + slot * SLOT_SIZE
        module_dir = manifest["_directory"]
        module_obj = obj_root / name
        module_obj.mkdir(parents=True, exist_ok=True)

        objects: list[Path] = []
        for source_name in manifest.get("sources", []):
            source = module_dir / source_name
            target = module_obj / (source.stem + ".o")
            run([str(cxx), *flags, *include_flags,
                 "-c", str(source), "-o", str(target)])
            objects.append(target)

        lib_obj = module_obj / "cu_lib.o"
        run([str(cxx), *flags, *include_flags,
             "-c", str(lib_source), "-o", str(lib_obj)])
        objects.append(lib_obj)

        elf = modules_out / (name + ".elf")
        run([str(ld), "-m", link_machine, "-T", str(linker_script),
             f"--defsym=__slot_base=0x{slot_base:x}", "--build-id=none",
             "-nostdlib", "-static", "-z", "max-page-size=0x1000",
             "-o", str(elf), *[str(o) for o in objects]])

        cukm = modules_out / (name + ".cukm")
        capability_args: list[str] = []
        for capability in manifest.get("capabilities", []):
            capability_args.extend(["--capability", str(capability)])
        run([sys.executable, str(cutool), "km", str(elf), "-o", str(cukm),
             "--name", name, "--module-version", version, "--slot", str(slot),
             "--kernel-abi", "1", "--entry", "cu_module_load",
             *capability_args])

        if manifest.get("bundle", True):
            entries.append({
                "name": name,
                "version": version,
                "slot": slot,
                "required": bool(manifest.get("required", True)),
                "file": str(cukm.relative_to(out)),
            })

    manifest_out = out / "bundle.json"
    manifest_out.write_text(
        json.dumps({"arch": args.arch, "modules": entries}, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"[modules] {len(entries)} module(s) -> {manifest_out}")
    if args.check:
        for entry in entries:
            print(f"  {entry['name']} slot={entry['slot']} {entry['file']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
