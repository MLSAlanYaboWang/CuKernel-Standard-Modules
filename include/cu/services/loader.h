#ifndef CU_SERVICES_LOADER_H
#define CU_SERVICES_LOADER_H

#include "cu/services/common.h"

#define CU_LOADER_SERVICE_NAME "cu.loader"
#define CU_LOADER_BUFFER_BYTES 4096u

/* Little-endian first four bytes of the two executable containers. */
#define CU_LOADER_MAGIC_CUEX 0x58455543u /* "CUEX" */
#define CU_LOADER_MAGIC_POEX 0x78456F50u /* "PoEx" */

typedef enum CuLoaderFormat {
    CU_LOADER_FORMAT_UNKNOWN = 0,
    CU_LOADER_FORMAT_CUEX = 1,
    CU_LOADER_FORMAT_POEX = 2
} CuLoaderFormat;

typedef struct CuLoaderImageInfo {
    CuU64 size;
    CuU32 magic;
    CuU32 format;
} CuLoaderImageInfo;

/*
 * cu.loader v1.  validate() reads a whole file into a 4 KiB module buffer
 * through api->fs_read, so it only accepts images that fit.  It reports the
 * bytes read, the first four bytes, and the detected CuEx/PoEx format.
 * run() returns CU_ERR_UNSUPPORTED until the kernel exposes an execute RPC.
 */
typedef struct CuLoaderVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*validate)(const char* path, CuLoaderImageInfo* output);
    CuI32 (*inspect)(const char* path, CuLoaderImageInfo* output);
    CuI32 (*run)(const char* path, const char* const* arguments,
                 CuU32 argument_count);
} CuLoaderVtable;

#endif /* CU_SERVICES_LOADER_H */
