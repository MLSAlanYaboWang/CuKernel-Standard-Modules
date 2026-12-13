#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/test.h"
#include "cu/services/thread.h"
#include "cu/services/time.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

char g_names[CU_THREAD_MAX_NAMES][CU_THREAD_NAME_BYTES];
CuU32 g_ids[CU_THREAD_MAX_NAMES];
CuU32 g_count = 0;
CuU32 g_next_id = 1;

CuI32 thread_register_self(const char* name, CuU32* id)
{
    if (name == 0 || name[0] == '\0' || id == 0) {
        return CU_ERR_INVALID;
    }
    if (g_count >= CU_THREAD_MAX_NAMES) {
        return CU_ERR_NOMEM;
    }
    cu_text_copy(g_names[g_count], CU_THREAD_NAME_BYTES, name);
    g_ids[g_count] = g_next_id;
    *id = g_next_id;
    ++g_next_id;
    ++g_count;
    return CU_OK;
}

CuU32 thread_count(void)
{
    return g_count;
}

const char* thread_name(CuU32 index)
{
    return index < g_count ? g_names[index] : 0;
}

CuI32 thread_create(const char* name, void (*entry)(void* argument),
                    void* argument, CuU32* id)
{
    CuU32 kernel_id = 0;
    CuU32 registry_id = 0;
    if (name == 0 || entry == 0 || id == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, thread_create) ||
        g_api->thread_create == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    if (thread_register_self(name, &registry_id) != CU_OK) {
        return CU_ERR_NOMEM;
    }
    const CuI32 status = g_api->thread_create(name, entry, argument,
                                              &kernel_id);
    if (status != CU_OK) {
        --g_count;
        return status;
    }
    g_ids[g_count - 1] = kernel_id;
    *id = kernel_id;
    return CU_OK;
}

CuI32 thread_spawn(const char* name, void (*entry)(void* argument),
                   void* argument, CuU32* id)
{
    return thread_create(name, entry, argument, id);
}

void thread_yield(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, thread_yield) &&
        g_api->thread_yield != 0) {
        g_api->thread_yield();
    }
}

void thread_sleep(CuU32 milliseconds)
{
    if (g_api != 0 && CU_API_HAS(g_api, thread_sleep) &&
        g_api->thread_sleep != 0) {
        g_api->thread_sleep(milliseconds);
        return;
    }
    if (milliseconds == 0 || g_api == 0 || g_api->ticks == 0) {
        return;
    }
    const CuU64 target =
        ((CuU64)milliseconds * CU_TIME_FREQUENCY_HZ + 999ull) / 1000ull;
    const CuU64 start = g_api->ticks();
    while (g_api->ticks() - start < target) {
    }
}

CuI32 thread_exit(CuU32 code)
{
    if (g_api == 0 || !CU_API_HAS(g_api, thread_exit) ||
        g_api->thread_exit == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    g_api->thread_exit(code);
    return CU_OK;
}

volatile CuU32 g_probe_ran = 0;

void probe_entry(void* argument)
{
    (void)argument;
    g_probe_ran = 1;
    if (g_api != 0 && CU_API_HAS(g_api, thread_exit) &&
        g_api->thread_exit != 0) {
        g_api->thread_exit(0);
    }
}

CuI32 thread_self_test(void)
{
    CuU32 id = 0;
    const CuU32 before = g_count;
    if (thread_register_self("cu.thread.selftest", &id) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (g_count != before + 1 || id == 0) {
        return CU_ERR_STATE;
    }
    if (thread_count() == 0 || thread_name(g_count - 1) == 0) {
        return CU_ERR_STATE;
    }
    if (g_api != 0 && CU_API_HAS(g_api, thread_create) &&
        g_api->thread_create != 0) {
        CuU32 kernel_id = 0;
        const CuU32 registry_before = g_count;
        if (thread_register_self("cu.thread.probe", &id) != CU_OK) {
            return CU_ERR_STATE;
        }
        if (g_api->thread_create("cu.thread.probe", probe_entry, 0,
                                 &kernel_id) != CU_OK) {
            --g_count;
            return CU_ERR_STATE;
        }
        g_ids[g_count - 1] = kernel_id;
        if (g_count != registry_before + 1) {
            return CU_ERR_STATE;
        }
        for (CuU32 spin = 0; spin < 1000 && g_probe_ran == 0; ++spin) {
            g_api->thread_yield();
            g_api->thread_sleep(1);
        }
        if (g_probe_ran == 0) {
            return CU_ERR_STATE;
        }
    }
    return CU_OK;
}

const CuThreadVtable g_vtable = {
    sizeof(CuThreadVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    thread_register_self,
    thread_count,
    thread_name,
    thread_create,
    thread_spawn,
    thread_yield,
    thread_sleep,
    thread_exit,
};

CuService g_service = {
    CU_THREAD_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 thread_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_count = 0;
    g_next_id = 1;
    return CU_OK;
}

CuI32 thread_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.thread", thread_self_test);
    return CU_OK;
}

void thread_stop(void)
{
}

void thread_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.thread",
    "1.1.0",
    CU_CAP_THREAD | CU_CAP_TIME,
    0,
    0,
    thread_init,
    thread_start,
    thread_stop,
    thread_deinit,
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
