#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/setting.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuI32 setting_get(const char* key, char* output, CuU32 capacity)
{
    if (key == 0 || key[0] == '\0' || output == 0 || capacity == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, setting_get) ||
        g_api->setting_get == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    output[0] = '\0';
    return g_api->setting_get(key, output, capacity);
}

CuI32 setting_set(const char* key, const char* value)
{
    if (key == 0 || key[0] == '\0' || value == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, setting_set) ||
        g_api->setting_set == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->setting_set(key, value);
}

CuI32 setting_flush(void)
{
    if (g_api == 0 || !CU_API_HAS(g_api, setting_set) ||
        g_api->setting_set == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    /* setting_set rewrites /system/settings.cfg synchronously. */
    return CU_OK;
}

CuI32 setting_self_test(void)
{
    char output[8];
    if (setting_get(0, output, sizeof(output)) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (setting_get("AutoRun", 0, sizeof(output)) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (setting_set(0, "1") != CU_ERR_INVALID ||
        setting_set("AutoRun", 0) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (setting_flush() != CU_OK) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuSettingVtable g_vtable = {
    sizeof(CuSettingVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    setting_get,
    setting_set,
    setting_flush,
};

CuService g_service = {
    CU_SETTING_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 setting_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 setting_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.setting", setting_self_test);
    return CU_OK;
}

void setting_stop(void)
{
}

void setting_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.setting",
    "1.1.0",
    CU_CAP_SETTING | CU_CAP_FS,
    0,
    0,
    setting_init,
    setting_start,
    setting_stop,
    setting_deinit,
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
