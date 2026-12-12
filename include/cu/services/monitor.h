#ifndef CU_SERVICES_MONITOR_H
#define CU_SERVICES_MONITOR_H

#include "cu/services/common.h"

#define CU_MONITOR_SERVICE_NAME "cu.monitor"

typedef struct CuMonitorSnapshot {
    CuU64 calls;
    CuU64 errors;
    CuU64 uptime_ticks;
    CuU64 uptime_milliseconds;
} CuMonitorSnapshot;

/*
 * cu.monitor v1.  note_call() and note_error() increment monotonic counters;
 * snapshot() samples them together with the platform tick counter.  Uptime
 * uses the 100 Hz cu.time frequency.
 */
typedef struct CuMonitorVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    void (*note_call)(void);
    void (*note_error)(void);
    CuI32 (*snapshot)(CuMonitorSnapshot* output);
    CuU64 (*uptime_milliseconds)(void);
} CuMonitorVtable;

#endif /* CU_SERVICES_MONITOR_H */
