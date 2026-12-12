#ifndef CU_SERVICES_PROCESS_H
#define CU_SERVICES_PROCESS_H

#include "cu/services/common.h"

#define CU_PROCESS_SERVICE_NAME "cu.process"
#define CU_PROCESS_MAX 32u
#define CU_PROCESS_NAME_BYTES 32u

/*
 * cu.process v1.  Beta 1.1 has no scheduler or process-control RPC, so
 * spawn(), wait() and exit_status() return CU_ERR_UNSUPPORTED.  The process
 * slot registry (register_process/count/name) is functional bookkeeping.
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
