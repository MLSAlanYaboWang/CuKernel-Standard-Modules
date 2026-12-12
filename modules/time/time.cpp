#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/test.h"
#include "cu/services/time.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuU64 time_ticks(void)
{
    if (g_api != 0 && g_api->ticks != 0) {
        return g_api->ticks();
    }
    return 0;
}

CuU32 time_frequency(void)
{
    return CU_TIME_FREQUENCY_HZ;
}

CuU64 time_milliseconds(void)
{
    return (time_ticks() * 1000ull) / CU_TIME_FREQUENCY_HZ;
}

void time_delay(CuU32 milliseconds)
{
    CuU64 target = 0;
    CuU64 start = 0;
    if (milliseconds == 0 || g_api == 0 || g_api->ticks == 0) {
        return;
    }
    target = ((CuU64)milliseconds * CU_TIME_FREQUENCY_HZ + 999ull) / 1000ull;
    start = g_api->ticks();
    while (g_api->ticks() - start < target) {
    }
}

CuI32 time_self_test(void)
{
    const CuU64 first = time_ticks();
    const CuU64 milliseconds = time_milliseconds();
    if (time_frequency() != CU_TIME_FREQUENCY_HZ) {
        return CU_ERR_STATE;
    }
    if (milliseconds < (first * 1000ull) / CU_TIME_FREQUENCY_HZ) {
        return CU_ERR_STATE;
    }
    time_delay(0);
    return CU_OK;
}

const CuTimeVtable g_vtable = {
    sizeof(CuTimeVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    time_ticks,
    time_frequency,
    time_milliseconds,
    time_delay,
};

CuService g_service = {
    CU_TIME_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 time_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 time_start(void)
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
        g_api->log(CU_LOG_INFO, "cu.time: ready (100 Hz)");
    }
    (void)cu_test_register(g_api, "cu.time", time_self_test);
    return CU_OK;
}

void time_stop(void)
{
}

void time_deinit(void)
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
    "cu.time",
    "1.1.0",
    CU_CAP_TIME | CU_CAP_LOG,
    g_dependencies,
    1,
    time_init,
    time_start,
    time_stop,
    time_deinit,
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
