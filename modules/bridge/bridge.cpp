#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/bridge.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

struct MappingEntry {
    CuU32 cu_number;
    CuU32 posix_number;
    CuU32 nt_number;
    char name[CU_BRIDGE_NAME_BYTES];
};

struct SeedEntry {
    CuU32 cu_number;
    CuU32 posix_number;
    CuU32 nt_number;
    const char* name;
};

/*
 * Linux x86_64 POSIX numbers.  NT numbers use the documented placeholder
 * range 0x1000 + cu_number because SSDT numbers depend on the NT build.
 */
const SeedEntry g_seed[] = {
    {CU_SYS_EXIT, 60, 0x1000, "exit"},
    {CU_SYS_WRITE, 1, 0x1001, "write"},
    {CU_SYS_OPEN, 2, 0x1002, "open"},
    {CU_SYS_READ, 0, 0x1003, "read"},
    {CU_SYS_CLOSE, 3, 0x1004, "close"},
    {CU_SYS_SEEK, 8, 0x1005, "seek"},
    {CU_SYS_STAT, 5, 0x1006, "stat"},
    {CU_SYS_ARGS, CU_BRIDGE_UNMAPPED, 0x1007, "args"},
    {CU_SYS_MKDIR, 83, 0x1008, "mkdir"},
    {CU_SYS_UNLINK, 87, 0x1009, "unlink"},
    {CU_SYS_LIST, CU_BRIDGE_UNMAPPED, 0x100A, "list"},
    {CU_SYS_GETCWD, 79, 0x100B, "getcwd"},
    {CU_SYS_CHDIR, 80, 0x100C, "chdir"},
    {CU_SYS_TICKS, 228, 0x100D, "ticks"},
    {CU_SYS_SLEEP, 35, 0x100E, "sleep"},
    {CU_SYS_GETPID, 39, 0x100F, "getpid"},
    {CU_SYS_ARCH, CU_BRIDGE_UNMAPPED, 0x1010, "arch"},
    {CU_SYS_SYS, CU_BRIDGE_UNMAPPED, 0x1011, "sys"},
    {CU_SYS_RENAME, 82, 0x1012, "rename"},
    {CU_SYS_TRUNCATE, 76, 0x1013, "truncate"},
};

constexpr CuU32 SEED_COUNT = sizeof(g_seed) / sizeof(g_seed[0]);

MappingEntry g_mappings[CU_BRIDGE_MAX_MAPPINGS];
CuU32 g_count = 0;

CuBool valid_system(CuU32 system)
{
    return (system == CU_SYS_ABI_CU || system == CU_SYS_ABI_POSIX ||
            system == CU_SYS_ABI_NT)
               ? CU_TRUE
               : CU_FALSE;
}

CuU32 mapping_number(const MappingEntry* entry, CuU32 system)
{
    if (system == CU_SYS_ABI_POSIX) {
        return entry->posix_number;
    }
    if (system == CU_SYS_ABI_NT) {
        return entry->nt_number;
    }
    return entry->cu_number;
}

CuI32 bridge_register(const CuSyscallMapping* mapping)
{
    if (mapping == 0 || mapping->name == 0 || mapping->name[0] == '\0') {
        return CU_ERR_INVALID;
    }
    for (CuU32 index = 0; index < g_count; ++index) {
        if (g_mappings[index].cu_number == mapping->cu_number) {
            g_mappings[index].posix_number = mapping->posix_number;
            g_mappings[index].nt_number = mapping->nt_number;
            cu_text_copy(g_mappings[index].name, CU_BRIDGE_NAME_BYTES,
                         mapping->name);
            return CU_OK;
        }
    }
    if (g_count >= CU_BRIDGE_MAX_MAPPINGS) {
        return CU_ERR_NOMEM;
    }
    g_mappings[g_count].cu_number = mapping->cu_number;
    g_mappings[g_count].posix_number = mapping->posix_number;
    g_mappings[g_count].nt_number = mapping->nt_number;
    cu_text_copy(g_mappings[g_count].name, CU_BRIDGE_NAME_BYTES, mapping->name);
    ++g_count;
    return CU_OK;
}

CuI32 bridge_lookup(CuU32 cu_number, CuSyscallInfo* output)
{
    if (output == 0) {
        return CU_ERR_INVALID;
    }
    for (CuU32 index = 0; index < g_count; ++index) {
        if (g_mappings[index].cu_number == cu_number) {
            output->cu_number = g_mappings[index].cu_number;
            output->posix_number = g_mappings[index].posix_number;
            output->nt_number = g_mappings[index].nt_number;
            cu_text_copy(output->name, CU_BRIDGE_NAME_BYTES,
                         g_mappings[index].name);
            return CU_OK;
        }
    }
    return CU_ERR_INVALID;
}

CuI32 bridge_translate(CuU32 from_system, CuU32 from_number, CuU32 to_system,
                       CuU32* output_number)
{
    if (output_number == 0 || !valid_system(from_system) ||
        !valid_system(to_system)) {
        return CU_ERR_INVALID;
    }
    if (from_system == to_system) {
        *output_number = from_number;
        return CU_OK;
    }
    for (CuU32 index = 0; index < g_count; ++index) {
        const MappingEntry* entry = &g_mappings[index];
        if (mapping_number(entry, from_system) != from_number) {
            continue;
        }
        const CuU32 target = mapping_number(entry, to_system);
        if (target == CU_BRIDGE_UNMAPPED) {
            return CU_ERR_UNSUPPORTED;
        }
        *output_number = target;
        return CU_OK;
    }
    return CU_ERR_INVALID;
}

CuU32 bridge_count(void)
{
    return g_count;
}

CuI32 bridge_self_test(void)
{
    CuSyscallInfo info;
    CuSyscallMapping probe;
    CuU32 translated = 0;

    if (bridge_lookup(CU_SYS_READ, &info) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (info.posix_number != 0) {
        return CU_ERR_STATE;
    }
    if (bridge_translate(CU_SYS_ABI_CU, CU_SYS_READ, CU_SYS_ABI_POSIX,
                         &translated) != CU_OK ||
        translated != 0) {
        return CU_ERR_STATE;
    }
    probe.cu_number = 0x7FFFFFF0u;
    probe.posix_number = 4096;
    probe.nt_number = 8192;
    probe.name = "cu.bridge.selftest";
    if (bridge_register(&probe) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (bridge_translate(CU_SYS_ABI_POSIX, 4096, CU_SYS_ABI_NT, &translated) !=
            CU_OK ||
        translated != 8192) {
        return CU_ERR_STATE;
    }
    if (bridge_lookup(0x7FFFFFF0u, &info) != CU_OK ||
        info.nt_number != 8192) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuBridgeVtable g_vtable = {
    sizeof(CuBridgeVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    bridge_register,
    bridge_lookup,
    bridge_translate,
    bridge_count,
};

CuService g_service = {
    CU_BRIDGE_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 bridge_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_count = 0;
    for (CuU32 index = 0; index < SEED_COUNT; ++index) {
        CuSyscallMapping mapping;
        mapping.cu_number = g_seed[index].cu_number;
        mapping.posix_number = g_seed[index].posix_number;
        mapping.nt_number = g_seed[index].nt_number;
        mapping.name = g_seed[index].name;
        (void)bridge_register(&mapping);
    }
    return CU_OK;
}

CuI32 bridge_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.bridge", bridge_self_test);
    return CU_OK;
}

void bridge_stop(void)
{
}

void bridge_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.bridge",
    "1.1.0",
    CU_CAP_BRIDGE | CU_CAP_PROCESS,
    0,
    0,
    bridge_init,
    bridge_start,
    bridge_stop,
    bridge_deinit,
    0,
};

} // namespace

extern "C" const CuModuleDescriptor* cu_module_load(const CuKernelApi* api,
                                                    CuModuleSelf* self)
{
    if (api == 0 || self == 0 || api->abi_major != CU_ABI_MAJOR) {
        return 0;
    }
    g_api = api;
    g_self = self;
    return &g_descriptor;
}
