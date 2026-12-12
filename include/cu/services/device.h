#ifndef CU_SERVICES_DEVICE_H
#define CU_SERVICES_DEVICE_H

#include "cu/services/common.h"

#define CU_DEVICE_SERVICE_NAME "cu.device"
#define CU_DEVICE_MAX 32u
#define CU_DEVICE_NAME_BYTES 48u

typedef struct CuDeviceInfo {
    CuU32 id;
    CuU32 bus;
    CuU32 class_code;
    CuU32 vendor;
    CuU32 device;
    CuU32 flags;
    char name[CU_DEVICE_NAME_BYTES];
} CuDeviceInfo;

/*
 * cu.device v1.  The table starts empty: Beta 1.1 has no kernel device RPC.
 * A discoverer (or a test) feeds entries through the weak
 * cu_device_register() hook or register_device(), and count()/info() expose
 * the static table.
 */
typedef struct CuDeviceVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuU32 (*count)(void);
    CuI32 (*info)(CuU32 index, CuDeviceInfo* output);
    CuI32 (*register_device)(const CuDeviceInfo* info);
} CuDeviceVtable;

#endif /* CU_SERVICES_DEVICE_H */
