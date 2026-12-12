#ifndef CU_SERVICES_LOG_H
#define CU_SERVICES_LOG_H

#include "cu/services/common.h"

#define CU_LOG_SERVICE_NAME "cu.log"

typedef CuI32 (*CuLogDumpCallback)(CuU32 level, const char* text,
                                   void* context);

/*
 * cu.log v1.  emit() appends a record to a 4 KiB in-module ring (32 records
 * of 128 bytes) and forwards the line to the kernel log.  count() returns the
 * monotonic number of emitted records.  dump() walks the ring oldest first
 * and returns the number of records offered to the callback.
 */
typedef struct CuLogVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*emit)(CuU32 level, const char* text);
    CuU32 (*count)(void);
    CuU32 (*dump)(CuLogDumpCallback callback, void* context);
} CuLogVtable;

#endif /* CU_SERVICES_LOG_H */
