#ifndef CU_SERVICES_DRIVER_H
#define CU_SERVICES_DRIVER_H

#include "cu/services/common.h"

#define CU_DRIVER_SERVICE_NAME "cu.driver"
#define CU_DRIVER_MAX 16u
#define CU_DRIVER_NAME_BYTES 48u
#define CU_DRIVER_VERSION_BYTES 24u
#define CU_DRIVER_DESCRIPTION_BYTES 96u

typedef struct CuDriverInfo {
    CuU32 id;
    CuU32 arch;          /* 1 x86_64, 2 aarch64, 0 any */
    CuU64 payload_size;
    CuU32 flags;         /* 1 validated, 2 payload for this arch */
    char name[CU_DRIVER_NAME_BYTES];
    char version[CU_DRIVER_VERSION_BYTES];
    char description[CU_DRIVER_DESCRIPTION_BYTES];
} CuDriverInfo;

/*
 * cu.driver v1.  The module mirrors the kernel's CuDv registry.  load()
 * validates a package and marks it loaded; unload() clears that state.
 * Platform-specific binding is a later milestone.
 */
typedef struct CuDriverVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuU32 (*count)(void);
    CuI32 (*info)(CuU32 index, CuDriverInfo* output);
    CuI32 (*load)(const char* name);
    CuI32 (*unload)(const char* name);
} CuDriverVtable;

#endif /* CU_SERVICES_DRIVER_H */
