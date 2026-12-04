#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"

namespace {

const CuKernelApi* g_api = nullptr;
CuModuleSelf* g_self = nullptr;

struct HelloVtable {
    CuU32 struct_size;
    CuU32 (*ping)(void);
};

CuU32 hello_ping(void)
{
    return 0x43554B4Eu; /* 'CUKN' */
}

const HelloVtable g_hello_vtable = {
    sizeof(HelloVtable),
    hello_ping,
};

CuService g_hello_service = {
    "cu.hello",
    CU_ABI_MAJOR,
    CU_ABI_MINOR,
    sizeof(CuService),
    &g_hello_vtable,
    nullptr,
    0,
    0,
};

void log_line(const char* text)
{
    if (g_api != nullptr && g_api->log != nullptr) {
        g_api->log(CU_LOG_INFO, text);
    }
}

CuI32 hello_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    log_line("cu.hello: init");
    return CU_OK;
}

CuI32 hello_start(void)
{
    log_line("cu.hello: start");
    if (g_api != nullptr && g_api->service_publish != nullptr) {
        const CuI32 status = g_api->service_publish(&g_hello_service);
        if (status != CU_OK) {
            log_line("cu.hello: service_publish failed");
            return status;
        }
    }
    log_line("cu.hello: ready");
    return CU_OK;
}

void hello_stop(void)
{
    log_line("cu.hello: stop");
}

void hello_deinit(void)
{
    log_line("cu.hello: deinit");
    g_api = nullptr;
    g_self = nullptr;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_ABI_MAJOR,
    CU_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.hello",
    "0.1.0",
    CU_CAP_LOG,
    nullptr,
    0,
    hello_init,
    hello_start,
    hello_stop,
    hello_deinit,
    nullptr,
};

} // namespace

extern "C" const CuModuleDescriptor* cu_module_load(const CuKernelApi* api,
                                                    CuModuleSelf* self)
{
    if (api == nullptr || self == nullptr) {
        return nullptr;
    }
    if (api->abi_major != CU_ABI_MAJOR) {
        return nullptr;
    }
    g_api = api;
    g_self = self;
    return &g_descriptor;
}
