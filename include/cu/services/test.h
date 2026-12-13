#ifndef CU_SERVICES_TEST_H
#define CU_SERVICES_TEST_H

#include "cu/services/common.h"
#include "cu/service.h"

#define CU_TEST_SERVICE_NAME "cu.test"
#define CU_TEST_MAX 32u
#define CU_TEST_NAME_BYTES 40u

typedef CuI32 (*CuTestFunction)(void);

/*
 * cu.test v1.  register_test() copies the name and callback into a static
 * table.  run_all() invokes each registered callback, counts CU_OK as a pass
 * and every other status as a failure, and reports every result through
 * api->log.  A module attempts registration from start() only when the test
 * service is already published; under the Beta 1.1 sequential loader that is
 * true only for modules loaded after cu.test (currently cu.hello).
 */
typedef struct CuTestVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*register_test)(const char* name, CuTestFunction function);
    CuU32 (*count)(void);
    CuI32 (*run_all)(CuU32* passed, CuU32* failed);
    const char* (*test_name)(CuU32 index);
} CuTestVtable;

/*
 * Shared helper: register one callback with the test service when it is
 * already present.  A missing service is not an error for the caller.
 */
static inline CuI32 cu_test_register(const CuKernelApi* api, const char* name,
                                     CuTestFunction function)
{
    CuService service;
    const CuTestVtable* vtable = 0;
    CuI32 status = CU_ERR_UNSUPPORTED;

    if (api == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    /* Beta 1.2 cores keep the registry so modules loaded before cu.test can
       still publish their self-tests. */
    if (CU_API_HAS(api, test_register) && api->test_register != 0) {
        return api->test_register(name, function);
    }
    if (api->service_lookup == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    service.name = CU_TEST_SERVICE_NAME;
    service.abi_major = CU_SERVICE_ABI_MAJOR;
    service.abi_minor = 0;
    service.struct_size = sizeof(CuService);
    service.vtable = 0;
    service.instance = 0;
    service.owner_module = 0;
    service.refcount = 0;
    if (api->service_lookup(service.name, service.abi_major, service.abi_minor,
                            &service) != CU_OK) {
        return CU_ERR_UNSUPPORTED;
    }
    vtable = (const CuTestVtable*)service.vtable;
    if (vtable != 0 && vtable->struct_size >= sizeof(CuTestVtable) &&
        vtable->abi_major == CU_SERVICE_ABI_MAJOR && vtable->register_test != 0) {
        status = vtable->register_test(name, function);
    }
    if (api->service_unref != 0) {
        api->service_unref(&service);
    }
    return status;
}

#endif /* CU_SERVICES_TEST_H */
