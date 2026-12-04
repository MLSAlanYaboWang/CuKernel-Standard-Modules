# CuKernel Standard Modules

The 19 standard CuKernel modules live here as independent, runtime-loaded
CuKM images.  Each `modules/<name>/module.json` declares its fixed slot,
dependencies, capabilities, architecture support, and sources.

## Build

The module repository is built by CuKernel's driver:

```sh
python build.py --kernel ../CuKernel --out build --arch amd64
```

or independently against the kernel SDK:

```sh
python tools/build.py --kernel ../CuKernel --sdk ../CuKernel/sdk --out build --check
```

The output is:

- `build/modules/<name>.cukm` — one fixed-base CuKM per module
- `build/bundle.json` — the CuMB manifest consumed by `cutool bundle`

CuKernel embeds the resulting `module_bundle.bin` into its image.  Modules run
in ring 0 and share the kernel address space; capability entries are a policy
boundary, not a sandbox.

## Current modules

- `hello` — bootstrap probe: logs, publishes `cu.hello`, exercises the CuKM
  loader, init/start/stop lifecycle, capability table, and service registry.
- `memory` — owns the 64 MiB kernel heap and publishes `cu.memory`; the core
  keeps only a boot heap for module loading.

The remaining standard modules are migrated in B1 onward.  A module must not
be added to the release bundle until its `module.json`, service header, tests,
and manifest are complete.
