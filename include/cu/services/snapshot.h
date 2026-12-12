#ifndef CU_SERVICES_SNAPSHOT_H
#define CU_SERVICES_SNAPSHOT_H

#include "cu/services/common.h"
#include "cu/snapshot.h"

#define CU_SNAPSHOT_SERVICE_NAME "cu.snapshot"
#define CU_SNAPSHOT_MAX_PROVIDERS 16u
#define CU_SNAPSHOT_NAME_BYTES 48u

/*
 * cu.snapshot v1.  The module keeps its own provider registry in module
 * memory; register_provider() copies the descriptor (and its name) into that
 * table and unregister_provider() removes it by name.  During start the
 * module also offers its own no-op provider to api->snapshot_register; the
 * Beta 1.1 core acknowledges that call with CU_ERR_UNSUPPORTED, which is not
 * fatal.
 */
typedef struct CuSnapshotVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*register_provider)(const CuSnapshotProvider* provider);
    CuI32 (*unregister_provider)(const char* name);
    CuU32 (*count)(void);
    const CuSnapshotProvider* (*enumerate)(CuU32 index);
} CuSnapshotVtable;

#endif /* CU_SERVICES_SNAPSHOT_H */
