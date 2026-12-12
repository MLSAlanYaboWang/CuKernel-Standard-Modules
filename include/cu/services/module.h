#ifndef CU_SERVICES_MODULE_H
#define CU_SERVICES_MODULE_H

#include "cu/services/common.h"

#define CU_MODULE_SERVICE_NAME "cu.module"

/*
 * cu.module v1.  count/name and service_count/service_name forward to the
 * Beta 1.1 kernel registry.  Dynamic load()/unload() return
 * CU_ERR_UNSUPPORTED: the 1.1 core loads the embedded bundle once at boot.
 */
typedef struct CuModuleServiceVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuU32 (*count)(void);
    const char* (*name)(CuU32 index);
    CuU32 (*service_count)(void);
    const char* (*service_name)(CuU32 index);
    CuI32 (*list)(char* buffer, CuU32 capacity, CuU32* written);
    CuI32 (*load)(const char* path);
    CuI32 (*unload)(const char* name);
} CuModuleServiceVtable;

#endif /* CU_SERVICES_MODULE_H */
