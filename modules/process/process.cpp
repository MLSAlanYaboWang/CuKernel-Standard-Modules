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
    (void)path;
    (void)arguments;
    (void)argument_count;
    (void)id;
    return CU_ERR_UNSUPPORTED;
}

CuI32 process_wait(CuU32 id, CuI32* status)
{
    (void)id;
    (void)status;
    return CU_ERR_UNSUPPORTED;
}

CuI32 process_exit_status(CuU32 id, CuI32* status)
{
    (void)id;
    (void)status;
    return CU_ERR_UNSUPPORTED;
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
    if (process_spawn("cu.process.selftest", 0, 0, 0) != CU_ERR_UNSUPPORTED) {
        return CU_ERR_STATE;
    }
    if (process_wait(0, 0) != CU_ERR_UNSUPPORTED ||
        process_exit_status(0, 0) != CU_ERR_UNSUPPORTED) {
        return CU_ERR_STATE;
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
