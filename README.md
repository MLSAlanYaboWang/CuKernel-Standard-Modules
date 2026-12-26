# CuKernel Standard Modules

The Beta 1.2.0 standard bundle contains twenty-one runtime-loaded CuKM images
on both AMD64 and AArch64: the nineteen required services in slots 0..18, the
optional `cu.hello` probe in slot 19, and the optional `cu.driver` CuDv
registry in slot 20.  `CuInstaller` (slot 21) is built for both architectures
but excluded from the boot bundle; load it on demand with
`LoadModule CuInstaller`.  Each `modules/<name>/module.json` declares its
fixed slot, dependencies, capabilities, architecture support, and sources;
each module publishes a versioned service through `api->service_publish`.
Shared vtable headers live in `include/cu/services/`.

Modules run in ring 0, use only the `CuKernelApi` from
`sdk/include/cu/kernel.h`, and are built freestanding (no C++ runtime,
exceptions, RTTI, or global constructors).  New Beta 1.1 API fields are used
only after checking `api->struct_size`.

## Slot table

| Slot | Module | Service state in Beta 1.1.0 |
|------|--------|-----------------------------|
| 0 | cu.log | functional: 4 KiB ring, emit/count/dump |
| 1 | cu.memory | functional: owns the kernel heap |
| 2 | cu.console | functional: write/put/columns/rows forwarding |
| 3 | cu.time | functional: ticks/frequency/milliseconds/delay |
| 4 | cu.thread | functional: kernel thread create/spawn/yield/sleep/exit |
| 5 | cu.device | table functional (starts empty); weak registration hook |
| 6 | cu.disk | functional: enumerate, read and write block devices |
| 7 | cu.fs | functional: whole-file and handle open/close, list, mkdir, remove |
| 8 | cu.net | functional: loopback, UDP connections, ICMP echo, configure |
| 9 | cu.process | functional: spawn CuEx/PoEx, wait, exit status, kill |
| 10 | cu.loader | functional: validate, inspect and run images up to 8 MiB |
| 11 | cu.setting | functional: get/set/flush over `/system/settings.cfg` |
| 12 | cu.power | functional: reboot/halt/shutdown forwarding |
| 13 | cu.monitor | functional: calls/errors/uptime counters and snapshot |
| 14 | cu.locker | functional: atomic test-and-set spin lock |
| 15 | cu.snapshot | provider registry functional; core registry shared with the kernel |
| 16 | cu.bridge | functional cu/posix/nt translation registry seeded from syscall.h |
| 17 | cu.module | functional: module/service count and name forwarding |
| 18 | cu.test | functional: registration and run-all with pass/fail logging |
| 19 | cu.hello | optional probe; publishes `cu.hello` |
| 20 | cu.driver | optional CuDv registry; publishes `cu.driver` |

Every module registers one self-test in `start()`.  The Beta 1.1 core keeps
the registry itself, so modules loaded before `cu.test` still publish their
self-tests; `ModuleTests` runs all nineteen release tests plus the optional
`cu.hello` probe and the optional `cu.driver` registry.

## Build

The module repository is built by CuKernel's driver:

```sh
python build.py --kernel ../CuKernel --out build --arch amd64
```

or independently against the kernel SDK:

```sh
python tools/build.py --kernel ../CuKernel --sdk ../CuKernel/sdk --out build --check
```

The driver adds `include/` to the compiler search path, sorts modules by slot,
and rejects duplicate slots or dependencies that point forward.  The output is:

- `build/modules/<name>.cukm` — one fixed-base CuKM per module
- `build/bundle.json` — the CuMB manifest consumed by `cutool bundle`

The manifest contains 21 entries with unique slots 0..20; `cu.hello` and
`cu.driver` are marked optional.  CuKernel embeds the resulting
`module_bundle.bin` into its image.  Capability entries are a policy boundary,
not a sandbox.
