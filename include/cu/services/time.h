#ifndef CU_SERVICES_TIME_H
#define CU_SERVICES_TIME_H

#include "cu/services/common.h"

#define CU_TIME_SERVICE_NAME "cu.time"
#define CU_TIME_FREQUENCY_HZ 100u

/*
 * cu.time v1.  The core programs the platform timer at 100 Hz; ticks() is
 * monotonic since boot.  delay() busy-waits on ticks and therefore must only
 * be used with interrupts enabled.
 */
typedef struct CuTimeVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuU64 (*ticks)(void);
    CuU32 (*frequency)(void);
    CuU64 (*milliseconds)(void);
    void (*delay)(CuU32 milliseconds);
} CuTimeVtable;

#endif /* CU_SERVICES_TIME_H */
