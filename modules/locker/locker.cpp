#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/locker.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

void locker_init(CuLock* lock)
{
    if (lock != 0) {
        __atomic_store_n(&lock->state, 0u, __ATOMIC_RELEASE);
    }
}

CuI32 locker_lock(CuLock* lock)
{
    if (lock == 0) {
        return CU_ERR_INVALID;
    }
    while (__atomic_exchange_n(&lock->state, 1u, __ATOMIC_ACQUIRE) != 0) {
    }
    return CU_OK;
}

CuI32 locker_trylock(CuLock* lock)
{
    if (lock == 0) {
        return CU_ERR_INVALID;
    }
    return __atomic_exchange_n(&lock->state, 1u, __ATOMIC_ACQUIRE) == 0
               ? CU_OK
               : CU_ERR_BUSY;
}

void locker_unlock(CuLock* lock)
{
    if (lock != 0) {
        __atomic_store_n(&lock->state, 0u, __ATOMIC_RELEASE);
    }
}

CuI32 locker_self_test(void)
{
    CuLock lock;
    locker_init(&lock);
    if (locker_trylock(&lock) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (locker_trylock(&lock) != CU_ERR_BUSY) {
        return CU_ERR_STATE;
    }
    locker_unlock(&lock);
    if (locker_trylock(&lock) != CU_OK) {
        return CU_ERR_STATE;
    }
    locker_unlock(&lock);
    if (locker_lock(0) != CU_ERR_INVALID ||
        locker_trylock(0) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuLockerVtable g_vtable = {
    sizeof(CuLockerVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    locker_init,
    locker_lock,
    locker_trylock,
    locker_unlock,
};

CuService g_service = {
    CU_LOCKER_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 locker_init_module(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 locker_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.locker", locker_self_test);
    return CU_OK;
}

void locker_stop(void)
{
}

void locker_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.locker",
    "1.1.0",
    CU_CAP_LOCKER | CU_CAP_THREAD,
    0,
    0,
    locker_init_module,
    locker_start,
    locker_stop,
    locker_deinit,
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
