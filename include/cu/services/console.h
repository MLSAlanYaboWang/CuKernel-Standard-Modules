#ifndef CU_SERVICES_CONSOLE_H
#define CU_SERVICES_CONSOLE_H

#include "cu/services/common.h"

#define CU_CONSOLE_SERVICE_NAME "cu.console"

/* cu.console v1: direct forwarding to the Beta 1.1 kernel console API. */
typedef struct CuConsoleVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    void (*write)(const char* text);
    void (*put)(CuU8 value);
    CuU32 (*columns)(void);
    CuU32 (*rows)(void);
} CuConsoleVtable;

#endif /* CU_SERVICES_CONSOLE_H */
