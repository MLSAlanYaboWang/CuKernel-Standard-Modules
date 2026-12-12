#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/monitor.h"
#include "cu/services/test.h"
#include "cu/services/time.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuU64 g_calls = 0;
CuU64 g_errors = 0;

void monitor_note_call(void)
{
    ++g_calls;
}

void monitor_note_error(void)
{
    ++g_errors;
}

CuU64 monitor_uptime_milliseconds(void)
{
    if (g_api == 0 || g_api->ticks == 0) {
        return 0;
    }
    return (g_api->ticks() * 1000ull) / CU_TIME_FREQUENCY_HZ;
}

CuI32 monitor_snapshot(CuMonitorSnapshot* output)
{
    if (output == 0) {
        return CU_ERR_INVALID;
    }
    output->calls = g_calls;
    output->errors = g_errors;
    output->uptime_ticks = (g_api != 0 && g_api->ticks != 0) ? g_api->ticks() : 0;
    output->uptime_milliseconds =
        (output->uptime_ticks * 1000ull) / CU_TIME_FREQUENCY_HZ;
    return CU_OK;
}

CuI32 monitor_self_test(void)
{
    CuMonitorSnapshot before;
    CuMonitorSnapshot after;
    if (monitor_snapshot(&before) != CU_OK) {
        return CU_ERR_STATE;
    }
    monitor_note_call();
    monitor_note_error();
    if (monitor_snapshot(&after) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (after.calls != before.calls + 1 || after.errors != before.errors + 1) {
        return CU_ERR_STATE;
    }
    if (after.uptime_milliseconds < before.uptime_milliseconds) {
        return CU_ERR_STATE;
    }
    if (monitor_snapshot(0) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuMonitorVtable g_vtable = {
    sizeof(CuMonitorVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    monitor_note_call,
    monitor_note_error,
    monitor_snapshot,
    monitor_uptime_milliseconds,
};

CuService g_service = {
    CU_MONITOR_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 monitor_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_calls = 0;
    g_errors = 0;
    return CU_OK;
}

CuI32 monitor_start(void)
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
        g_api->log(CU_LOG_INFO, "cu.monitor: counters online");
    }
    (void)cu_test_register(g_api, "cu.monitor", monitor_self_test);
    return CU_OK;
}

void monitor_stop(void)
{
}

void monitor_deinit(void)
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
    "cu.monitor",
    "1.1.0",
    CU_CAP_MONITOR | CU_CAP_LOG,
    g_dependencies,
    1,
    monitor_init,
    monitor_start,
    monitor_stop,
    monitor_deinit,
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
