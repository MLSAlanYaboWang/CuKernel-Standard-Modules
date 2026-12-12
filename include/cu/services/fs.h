#ifndef CU_SERVICES_FS_H
#define CU_SERVICES_FS_H

#include "cu/services/common.h"

#define CU_FS_SERVICE_NAME "cu.fs"
#define CU_FS_WRITE_TRUNCATE 0u
#define CU_FS_WRITE_APPEND 1u

/*
 * cu.fs v1.
 *
 * read() and write() are whole-file operations over the Beta 1.1 kernel
 * fs_read/fs_write API.  read() requires the whole file to fit in capacity
 * and reports the file size through size.  write() uses CU_FS_WRITE_TRUNCATE
 * (0) or CU_FS_WRITE_APPEND (1).
 *
 * open()/close() would create a streaming handle, which the 1.1 core cannot
 * represent; they return CU_ERR_UNSUPPORTED.  list(), mkdir() and remove()
 * also return CU_ERR_UNSUPPORTED until the filesystem RPC exposes directory
 * mutation and enumeration.
 */
typedef struct CuFsVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*read)(const char* path, void* buffer, CuU64 capacity, CuU64* size);
    CuI32 (*write)(const char* path, const void* buffer, CuU64 size, CuU32 flags);
    CuI32 (*open)(const char* path, CuU32 flags, CuU32* handle);
    CuI32 (*close)(CuU32 handle);
    CuI32 (*list)(const char* path, void* buffer, CuU64 capacity, CuU64* size);
    CuI32 (*mkdir)(const char* path);
    CuI32 (*remove)(const char* path);
} CuFsVtable;

#endif /* CU_SERVICES_FS_H */
