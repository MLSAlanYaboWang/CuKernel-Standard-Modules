#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/module.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuU32 module_count(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, module_count) &&
        g_api->module_count != 0) {
        return g_api->module_count();
    }
    return 0;
}

const char* module_name(CuU32 index)
{
    if (g_api != 0 && CU_API_HAS(g_api, module_name) &&
        g_api->module_name != 0) {
        return g_api->module_name(index);
    }
    return 0;
}

CuU32 module_service_count(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, service_count) &&
        g_api->service_count != 0) {
        return g_api->service_count();
    }
    return 0;
}

const char* module_service_name(CuU32 index)
{
    if (g_api != 0 && CU_API_HAS(g_api, service_name) &&
        g_api->service_name != 0) {
        return g_api->service_name(index);
    }
    return 0;
}

CuI32 module_list(char* buffer, CuU32 capacity, CuU32* written)
{
    CuU32 position = 0;
    const CuU32 count = module_count();
    if (buffer == 0 || written == 0 || capacity == 0) {
        return CU_ERR_INVALID;
    }
    for (CuU32 index = 0; index < count; ++index) {
        const char* name = module_name(index);
        CuU32 offset = 0;
        if (name == 0) {
            continue;
        }
        while (name[offset] != '\0' && position + 1 < capacity) {
            buffer[position] = name[offset];
            ++position;
            ++offset;
        }
        if (position + 1 < capacity) {
            buffer[position] = '\n';
            ++position;
        }
    }
    buffer[position] = '\0';
    *written = position;
    return CU_OK;
}

CuI32 module_load(const char* path)
{
    if (path == 0 || path[0] == '\0') {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, module_load) ||
        g_api->module_load == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->module_load(path);
}

CuI32 module_unload(const char* name)
{
    if (name == 0 || name[0] == '\0') {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, module_unload) ||
        g_api->module_unload == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->module_unload(name);
}

CuI32 module_self_test(void)
{
    if (module_count() == 0 || module_name(0) == 0) {
        return CU_ERR_STATE;
    }
    if (module_name(module_count()) != 0) {
        return CU_ERR_STATE;
    }
    if (module_service_count() == 0 || module_service_name(0) == 0) {
        return CU_ERR_STATE;
    }
    if (module_load(0) != CU_ERR_INVALID || module_unload(0) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuModuleServiceVtable g_vtable = {
    sizeof(CuModuleServiceVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    module_count,
    module_name,
    module_service_count,
    module_service_name,
    module_list,
    module_load,
    module_unload,
};

CuService g_service = {
    CU_MODULE_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 module_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 module_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.module", module_self_test);
    return CU_OK;
}

void module_stop(void)
{
}

void module_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.module",
    "1.1.0",
    CU_CAP_MODULE | CU_CAP_LOADER,
    0,
    0,
    module_init,
    module_start,
    module_stop,
    module_deinit,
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
