#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/snapshot.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

struct ProviderSlot {
    CuSnapshotProvider provider;
    char name[CU_SNAPSHOT_NAME_BYTES];
};

ProviderSlot g_providers[CU_SNAPSHOT_MAX_PROVIDERS];
CuU32 g_count = 0;

CuI32 save_noop(void* instance, CuSnapshotWriter* writer)
{
    (void)instance;
    (void)writer;
    return CU_OK;
}

CuI32 restore_noop(void* instance, CuSnapshotReader* reader)
{
    (void)instance;
    (void)reader;
    return CU_OK;
}

const CuSnapshotProvider g_own_provider = {
    sizeof(CuSnapshotProvider),
    "cu.snapshot",
    1,
    0,
    save_noop,
    restore_noop,
    0,
};

CuI32 register_provider_internal(const CuSnapshotProvider* provider)
{
    if (provider == 0 || provider->name == 0 || provider->name[0] == '\0') {
        return CU_ERR_INVALID;
    }
    for (CuU32 index = 0; index < g_count; ++index) {
        if (cu_text_equal(g_providers[index].name, provider->name)) {
            return CU_ERR_BUSY;
        }
    }
    if (g_count >= CU_SNAPSHOT_MAX_PROVIDERS) {
        return CU_ERR_NOMEM;
    }
    g_providers[g_count].provider = *provider;
    cu_text_copy(g_providers[g_count].name, CU_SNAPSHOT_NAME_BYTES,
                 provider->name);
    g_providers[g_count].provider.name = g_providers[g_count].name;
    ++g_count;
    return CU_OK;
}

CuI32 unregister_provider_internal(const char* name)
{
    if (name == 0) {
        return CU_ERR_INVALID;
    }
    for (CuU32 index = 0; index < g_count; ++index) {
        if (cu_text_equal(g_providers[index].name, name)) {
            for (CuU32 move = index + 1; move < g_count; ++move) {
                g_providers[move - 1] = g_providers[move];
                g_providers[move - 1].provider.name =
                    g_providers[move - 1].name;
            }
            --g_count;
            return CU_OK;
        }
    }
    return CU_ERR_INVALID;
}

CuU32 snapshot_count(void)
{
    return g_count;
}

const CuSnapshotProvider* snapshot_enumerate(CuU32 index)
{
    return index < g_count ? &g_providers[index].provider : 0;
}

CuI32 snapshot_self_test(void)
{
    CuSnapshotProvider probe;
    CuU32 before = 0;

    if (g_count == 0 || snapshot_enumerate(0) == 0) {
        return CU_ERR_STATE;
    }
    (void)unregister_provider_internal("cu.snapshot.selftest");
    before = g_count;
    probe.struct_size = sizeof(CuSnapshotProvider);
    probe.name = "cu.snapshot.selftest";
    probe.version = 1;
    probe.flags = 0;
    probe.save = save_noop;
    probe.restore = restore_noop;
    probe.instance = 0;
    if (register_provider_internal(&probe) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (g_count != before + 1) {
        return CU_ERR_STATE;
    }
    if (unregister_provider_internal("cu.snapshot.selftest") != CU_OK) {
        return CU_ERR_STATE;
    }
    if (g_count != before) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuSnapshotVtable g_vtable = {
    sizeof(CuSnapshotVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    register_provider_internal,
    unregister_provider_internal,
    snapshot_count,
    snapshot_enumerate,
};

CuService g_service = {
    CU_SNAPSHOT_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 snapshot_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_count = 0;
    return CU_OK;
}

CuI32 snapshot_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)register_provider_internal(&g_own_provider);
    if (CU_API_HAS(g_api, snapshot_register) &&
        g_api->snapshot_register != 0) {
        /* Beta 1.1 core acknowledges this with CU_ERR_UNSUPPORTED. */
        (void)g_api->snapshot_register(&g_own_provider);
    }
    (void)cu_test_register(g_api, "cu.snapshot", snapshot_self_test);
    return CU_OK;
}

void snapshot_stop(void)
{
}

void snapshot_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.snapshot",
    "1.1.0",
    CU_CAP_SNAPSHOT | CU_CAP_MEMORY,
    0,
    0,
    snapshot_init,
    snapshot_start,
    snapshot_stop,
    snapshot_deinit,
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
