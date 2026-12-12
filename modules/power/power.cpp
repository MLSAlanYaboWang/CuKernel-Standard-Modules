#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/power.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

void power_reboot(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, power_reboot) &&
        g_api->power_reboot != 0) {
        g_api->power_reboot();
    }
}

void power_halt(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, power_halt) &&
        g_api->power_halt != 0) {
        g_api->power_halt();
    }
}

void power_shutdown(void)
{
    power_halt();
}

CuI32 power_self_test(void)
{
    /* Never invoke reboot/halt from a test; only verify the API is wired. */
    if (!CU_API_HAS(g_api, power_reboot) ||
        !CU_API_HAS(g_api, power_halt)) {
        return CU_ERR_UNSUPPORTED;
    }
    if (g_api->power_reboot == 0 || g_api->power_halt == 0) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuPowerVtable g_vtable = {
    sizeof(CuPowerVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    power_reboot,
    power_halt,
    power_shutdown,
};

CuService g_service = {
    CU_POWER_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 power_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 power_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    if (g_api->log != 0) {
        g_api->log(CU_LOG_INFO, "cu.power: ready");
    }
    (void)cu_test_register(g_api, "cu.power", power_self_test);
    return CU_OK;
}

void power_stop(void)
{
}

void power_deinit(void)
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
    "cu.power",
    "1.1.0",
    CU_CAP_POWER | CU_CAP_LOG,
    g_dependencies,
    1,
    power_init,
    power_start,
    power_stop,
    power_deinit,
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
