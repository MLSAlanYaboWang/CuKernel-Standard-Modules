#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/process.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

char g_names[CU_PROCESS_MAX][CU_PROCESS_NAME_BYTES];
CuU32 g_ids[CU_PROCESS_MAX];
CuU32 g_count = 0;
CuU32 g_next_id = 1;

CuI32 process_register(const char* name, CuU32* id)
{
    if (name == 0 || name[0] == '\0' || id == 0) {
        return CU_ERR_INVALID;
    }
    if (g_count >= CU_PROCESS_MAX) {
        return CU_ERR_NOMEM;
    }
    cu_text_copy(g_names[g_count], CU_PROCESS_NAME_BYTES, name);
    g_ids[g_count] = g_next_id;
    *id = g_next_id;
    ++g_next_id;
    ++g_count;
    return CU_OK;
}

CuU32 process_count(void)
{
    return g_count;
}

const char* process_name(CuU32 index)
{
    return index < g_count ? g_names[index] : 0;
}

CuI32 process_spawn(const char* path, const char* const* arguments,
                    CuU32 argument_count, CuU32* id)
{
    CuU32 kernel_id = 0;
    CuU32 registry_id = 0;
    if (path == 0 || path[0] == '\0' || id == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, process_spawn) ||
        g_api->process_spawn == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    if (process_register(path, &registry_id) != CU_OK) {
        return CU_ERR_NOMEM;
    }
    const CuI32 status = g_api->process_spawn(path, arguments,
                                              argument_count, &kernel_id);
    if (status != CU_OK) {
        --g_count;
        return status;
    }
    g_ids[g_count - 1] = kernel_id;
    *id = kernel_id;
    return CU_OK;
}

CuI32 process_wait(CuU32 id, CuI32* status)
{
    if (status == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, process_wait) ||
        g_api->process_wait == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    {
        CuI32 result = 0;
        const CuI32 wait_status = g_api->process_wait(id, &result);
        if (wait_status != CU_OK) {
            return wait_status;
        }
        *status = result;
        return CU_OK;
    }
}

CuI32 process_exit_status(CuU32 id, CuI32* status)
{
    if (status == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, process_exit_status) ||
        g_api->process_exit_status == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    {
        CuI32 result = 0;
        const CuI32 query_status = g_api->process_exit_status(id, &result);
        if (query_status != CU_OK) {
            return query_status;
        }
        *status = result;
        return CU_OK;
    }
}

CuI32 process_self_test(void)
{
    CuU32 id = 0;
    const CuU32 before = g_count;
    if (process_register("cu.process.selftest", &id) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (g_count != before + 1 || id == 0 || process_name(g_count - 1) == 0) {
        return CU_ERR_STATE;
    }
    if (g_api != 0 && CU_API_HAS(g_api, process_spawn) &&
        g_api->process_spawn != 0) {
        CuU32 process_id = 0;
        CuI32 status = 0;
        const CuI32 spawned =
            g_api->process_spawn("/disk1/__cu_process_selftest__", 0, 0,
                                 &process_id);
        if (spawned != CU_ERR_INVALID && spawned != CU_ERR_UNSUPPORTED &&
            spawned != CU_ERR_IO && spawned != CU_ERR_NOMEM &&
            spawned != CU_OK) {
            return CU_ERR_STATE;
        }
        if (spawned == CU_OK && g_api->process_wait != 0 &&
            g_api->process_wait(process_id, &status) != CU_OK) {
            return CU_ERR_STATE;
        }
    }
    return CU_OK;
}

const CuProcessVtable g_vtable = {
    sizeof(CuProcessVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    process_register,
    process_count,
    process_name,
    process_spawn,
    process_wait,
    process_exit_status,
};

CuService g_service = {
    CU_PROCESS_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 process_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_count = 0;
    g_next_id = 1;
    return CU_OK;
}

CuI32 process_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.process", process_self_test);
    return CU_OK;
}

void process_stop(void)
{
}

void process_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.process",
    "1.1.0",
    CU_CAP_PROCESS | CU_CAP_LOADER,
    0,
    0,
    process_init,
    process_start,
    process_stop,
    process_deinit,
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
