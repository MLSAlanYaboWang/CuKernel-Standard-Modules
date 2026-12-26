#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/driver.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuDriverInfo g_drivers[CU_DRIVER_MAX];
CuU32 g_count = 0;

CuU32 driver_count(void)
{
    return g_count;
}

CuI32 driver_info(CuU32 index, CuDriverInfo* output)
{
    if (output == 0 || index >= g_count) {
        return CU_ERR_INVALID;
    }
    *output = g_drivers[index];
    return CU_OK;
}

CuI32 driver_load(const char* name)
{
    if (g_api == 0 || name == 0 || name[0] == '\0') {
        return CU_ERR_INVALID;
    }
    if (!CU_API_HAS(g_api, driver_load) || g_api->driver_load == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->driver_load(name);
}

CuI32 driver_unload(const char* name)
{
    if (g_api == 0 || name == 0 || name[0] == '\0') {
        return CU_ERR_INVALID;
    }
    if (!CU_API_HAS(g_api, driver_unload) || g_api->driver_unload == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->driver_unload(name);
}

CuI32 driver_self_test(void)
{
    CuDriverInfo probe;
    if (g_count != 0 && driver_info(0, &probe) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (driver_info(g_count, &probe) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (driver_load("cu.driver.no-such-driver") == CU_OK) {
        return CU_ERR_STATE;
    }
    if (driver_unload("cu.driver.no-such-driver") == CU_OK) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuDriverVtable g_vtable = {
    sizeof(CuDriverVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    driver_count,
    driver_info,
    driver_load,
    driver_unload,
};

CuService g_service = {
    CU_DRIVER_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 driver_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_count = 0;
    return CU_OK;
}

void discover_kernel_drivers(void)
{
    if (g_api == 0 || !CU_API_HAS(g_api, driver_count) ||
        g_api->driver_count == 0) {
        return;
    }
    const CuU32 count = g_api->driver_count();
    for (CuU32 index = 0; index < count && g_count < CU_DRIVER_MAX;
         ++index) {
        CuDriverInfo info;
        info.id = index;
        info.arch = 0;
        info.payload_size = 0;
        info.flags = 0;
        info.name[0] = '\0';
        info.version[0] = '\0';
        info.description[0] = '\0';
        if (g_api->driver_info == 0 ||
            g_api->driver_info(index, info.name, CU_DRIVER_NAME_BYTES,
                               info.version, CU_DRIVER_VERSION_BYTES,
                               info.description, CU_DRIVER_DESCRIPTION_BYTES,
                               &info.arch, &info.payload_size,
                               &info.flags) != CU_OK) {
            continue;
        }
        g_drivers[g_count++] = info;
    }
}

CuI32 driver_start(void)
{
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    discover_kernel_drivers();
    const CuI32 status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    if (g_api->log != 0) {
        g_api->log(CU_LOG_INFO, "cu.driver: CuDv registry online");
    }
    (void)cu_test_register(g_api, "cu.driver", driver_self_test);
    return CU_OK;
}

void driver_stop(void)
{
}

void driver_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const char* const g_dependencies[] = {"cu.log"};

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.driver",
    "1.2.0",
    CU_CAP_DRIVER | CU_CAP_LOG,
    g_dependencies,
    1,
    driver_init,
    driver_start,
    driver_stop,
    driver_deinit,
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
