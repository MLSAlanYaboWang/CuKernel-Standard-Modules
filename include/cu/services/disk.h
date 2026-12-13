#ifndef CU_SERVICES_DISK_H
#define CU_SERVICES_DISK_H

#include "cu/services/common.h"

#define CU_DISK_SERVICE_NAME "cu.disk"
#define CU_DISK_MAX 8u
#define CU_DISK_NAME_BYTES 48u

typedef struct CuDiskInfo {
    CuU32 index;
    CuU32 sector_size;
    CuU64 sector_count;
    CuU32 flags;
    char name[CU_DISK_NAME_BYTES];
} CuDiskInfo;

/*
 * cu.disk v1.  count()/info() enumerate the core block devices; read() and
 * write() forward LBA requests through the capability-gated kernel API.
 */
typedef struct CuDiskVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuU32 (*count)(void);
    CuI32 (*info)(CuU32 index, CuDiskInfo* output);
    CuI32 (*read)(CuU32 disk, CuU64 lba, void* buffer, CuU32 sectors);
    CuI32 (*write)(CuU32 disk, CuU64 lba, const void* buffer, CuU32 sectors);
} CuDiskVtable;

#endif /* CU_SERVICES_DISK_H */
