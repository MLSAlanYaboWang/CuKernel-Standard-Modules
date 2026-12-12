#ifndef CU_SERVICES_LOCKER_H
#define CU_SERVICES_LOCKER_H

#include "cu/services/common.h"

#define CU_LOCKER_SERVICE_NAME "cu.locker"

/* A caller-owned spin lock.  Zero-initialize or call init() before use. */
typedef struct CuLock {
    volatile CuU32 state;
} CuLock;

typedef struct CuLockerVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    void (*init)(CuLock* lock);
    CuI32 (*lock)(CuLock* lock);
    CuI32 (*trylock)(CuLock* lock);
    void (*unlock)(CuLock* lock);
} CuLockerVtable;

#endif /* CU_SERVICES_LOCKER_H */
