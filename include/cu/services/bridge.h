#ifndef CU_SERVICES_BRIDGE_H
#define CU_SERVICES_BRIDGE_H

#include "cu/services/common.h"
#include "cu/syscall.h"

#define CU_BRIDGE_SERVICE_NAME "cu.bridge"
#define CU_BRIDGE_MAX_MAPPINGS 48u
#define CU_BRIDGE_NAME_BYTES 32u
#define CU_BRIDGE_UNMAPPED 0xFFFFFFFFu

typedef struct CuSyscallMapping {
    CuU32 cu_number;
    CuU32 posix_number;
    CuU32 nt_number;
    const char* name;
} CuSyscallMapping;

typedef struct CuSyscallInfo {
    CuU32 cu_number;
    CuU32 posix_number;
    CuU32 nt_number;
    char name[CU_BRIDGE_NAME_BYTES];
} CuSyscallInfo;

/*
 * cu.bridge v1.  A translation table keyed by the Cu syscall number.  The
 * table is seeded from sdk/include/cu/syscall.h with Linux x86_64 POSIX
 * numbers; the NT column uses a stable placeholder range (0x1000 + the Cu
 * number) because SSDT numbers are build-specific.  register_mapping() adds
 * or replaces a row, lookup() finds one, and translate() converts a number
 * between CU_SYS_ABI_CU, CU_SYS_ABI_POSIX and CU_SYS_ABI_NT.
 */
typedef struct CuBridgeVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*register_mapping)(const CuSyscallMapping* mapping);
    CuI32 (*lookup)(CuU32 cu_number, CuSyscallInfo* output);
    CuI32 (*translate)(CuU32 from_system, CuU32 from_number, CuU32 to_system,
                       CuU32* output_number);
    CuU32 (*count)(void);
} CuBridgeVtable;

#endif /* CU_SERVICES_BRIDGE_H */
