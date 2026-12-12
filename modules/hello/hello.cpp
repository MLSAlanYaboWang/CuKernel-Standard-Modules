#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = nullptr;
CuModuleSelf* g_self = nullptr;

struct HelloVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuU32 (*ping)(void);
};

CuU32 hello_ping(void)
{
    return 0x43554B4Eu; /* 'CUKN' */
}

CuI32 hello_self_test(void)
{
    return hello_ping() == 0x43554B4Eu ? CU_OK : CU_ERR_STATE;
}

const HelloVtable g_hello_vtable = {
    sizeof(HelloVtable),
    CU_ABI_MAJOR,
    CU_ABI_MINOR,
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
    (void)cu_test_register(g_api, "cu.hello", hello_self_test);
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

const char* const g_dependencies[] = {"cu.log"};

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_ABI_MAJOR,
    CU_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT | CU_MODULE_FLAG_OPTIONAL,
    "cu.hello",
    "0.1.0",
    CU_CAP_LOG,
    g_dependencies,
    1,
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
