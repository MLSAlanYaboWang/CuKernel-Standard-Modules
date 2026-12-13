#ifndef CU_SERVICES_PROCESS_H
#define CU_SERVICES_PROCESS_H

#include "cu/services/common.h"

#define CU_PROCESS_SERVICE_NAME "cu.process"
#define CU_PROCESS_MAX 32u
#define CU_PROCESS_NAME_BYTES 32u

/*
 * cu.process v1.  spawn() loads a CuEx/PoEx image and runs it in a kernel
 * thread with its own user address space; wait() blocks until it exits and
 * exit_status() polls the recorded code.  The registry records every launch.
 */
typedef struct CuProcessVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*register_process)(const char* name, CuU32* id);
    CuU32 (*count)(void);
    const char* (*name)(CuU32 index);
    CuI32 (*spawn)(const char* path, const char* const* arguments,
                   CuU32 argument_count, CuU32* id);
    CuI32 (*wait)(CuU32 id, CuI32* status);
    CuI32 (*exit_status)(CuU32 id, CuI32* status);
} CuProcessVtable;

#endif /* CU_SERVICES_PROCESS_H */
