# CuKernel Standard Modules

The Beta 1.1.0 standard bundle contains twenty runtime-loaded CuKM images:
the nineteen required services in slots 0..18 plus the optional `cu.hello`
probe in slot 19.  Each `modules/<name>/module.json` declares its fixed slot,
dependencies, capabilities, architecture support, and sources; each module
publishes a versioned service through `api->service_publish`.  Shared vtable
headers live in `include/cu/services/`.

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
| 4 | cu.thread | registry functional; create/spawn/exit unsupported |
| 5 | cu.device | table functional (starts empty); weak registration hook |
| 6 | cu.disk | proxy only: count 0, read/write unsupported until 1.2 |
| 7 | cu.fs | whole-file read/write functional; streaming handles/list/mkdir/remove unsupported |
| 8 | cu.net | functional bounded loopback queue; address 0 |
| 9 | cu.process | registry functional; spawn/wait/exit_status unsupported |
| 10 | cu.loader | validate/inspect functional (4 KiB image limit); run unsupported |
| 11 | cu.setting | functional: get/set/flush over `/system/settings.cfg` |
| 12 | cu.power | functional: reboot/halt/shutdown forwarding |
| 13 | cu.monitor | functional: calls/errors/uptime counters and snapshot |
| 14 | cu.locker | functional: atomic test-and-set spin lock |
| 15 | cu.snapshot | provider registry functional; own no-op provider offered to core |
| 16 | cu.bridge | functional cu/posix/nt translation registry seeded from syscall.h |
| 17 | cu.module | functional: module/service count and name forwarding |
| 18 | cu.test | functional: registration and run-all with pass/fail logging |
| 19 | cu.hello | optional probe; publishes `cu.hello` |

Every module registers one self-test with `cu.test` from `start()` when the
test service is already published.  Under the Beta 1.1 sequential loader that
is true for modules loaded after slot 18 (currently `cu.hello`); earlier
modules keep their self-test in `start()` and register automatically once a
loader initializes all modules before starting them.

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

The manifest contains 20 entries with unique slots 0..19; `cu.hello` is
marked optional.  CuKernel embeds the resulting `module_bundle.bin` into its
image.  Capability entries are a policy boundary, not a sandbox.
