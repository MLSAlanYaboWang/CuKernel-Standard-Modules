#ifndef CU_SERVICES_POWER_H
#define CU_SERVICES_POWER_H

#include "cu/services/common.h"

#define CU_POWER_SERVICE_NAME "cu.power"

/* cu.power v1: reboot/halt/shutdown forward to the Beta 1.1 kernel API. */
typedef struct CuPowerVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    void (*reboot)(void);
    void (*halt)(void);
    void (*shutdown)(void);
} CuPowerVtable;

#endif /* CU_SERVICES_POWER_H */
