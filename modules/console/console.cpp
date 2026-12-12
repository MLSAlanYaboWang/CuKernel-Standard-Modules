#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/console.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

void console_write(const char* text)
{
    if (g_api != 0 && CU_API_HAS(g_api, console_write) &&
        g_api->console_write != 0) {
        g_api->console_write(text != 0 ? text : "");
    }
}

void console_put(CuU8 value)
{
    if (g_api != 0 && CU_API_HAS(g_api, console_put) &&
        g_api->console_put != 0) {
        g_api->console_put(value);
    }
}

CuU32 console_columns(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, console_columns) &&
        g_api->console_columns != 0) {
        return g_api->console_columns();
    }
    return 0;
}

CuU32 console_rows(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, console_rows) &&
        g_api->console_rows != 0) {
        return g_api->console_rows();
    }
    return 0;
}

CuI32 console_self_test(void)
{
    if (!CU_API_HAS(g_api, console_write) ||
        !CU_API_HAS(g_api, console_put) ||
        !CU_API_HAS(g_api, console_columns) ||
        !CU_API_HAS(g_api, console_rows)) {
        return CU_ERR_UNSUPPORTED;
    }
    if (console_columns() == 0 || console_rows() == 0) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuConsoleVtable g_vtable = {
    sizeof(CuConsoleVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    console_write,
    console_put,
    console_columns,
    console_rows,
};

CuService g_service = {
    CU_CONSOLE_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 console_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 console_start(void)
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
        g_api->log(CU_LOG_INFO, "cu.console: ready");
    }
    (void)cu_test_register(g_api, "cu.console", console_self_test);
    return CU_OK;
}

void console_stop(void)
{
}

void console_deinit(void)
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
    "cu.console",
    "1.1.0",
    CU_CAP_CONSOLE | CU_CAP_LOG,
    g_dependencies,
    1,
    console_init,
    console_start,
    console_stop,
    console_deinit,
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
