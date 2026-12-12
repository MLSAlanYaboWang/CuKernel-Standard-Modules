#ifndef CU_SERVICES_THREAD_H
#define CU_SERVICES_THREAD_H

#include "cu/services/common.h"

#define CU_THREAD_SERVICE_NAME "cu.thread"
#define CU_THREAD_MAX_NAMES 32u
#define CU_THREAD_NAME_BYTES 32u

/*
 * cu.thread v1.
 *
 * Beta 1.1 has no kernel thread-create RPC.  register_self(), count() and
 * name() maintain a bookkeeping registry so a module can record named
 * execution contexts.  create() and spawn() return CU_ERR_UNSUPPORTED until
 * the scheduler RPC lands.  yield() is a cooperative no-op, sleep() waits on
 * the platform tick counter, and exit() returns CU_ERR_UNSUPPORTED.
 */
typedef struct CuThreadVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*register_self)(const char* name, CuU32* id);
    CuU32 (*count)(void);
    const char* (*name)(CuU32 index);
    CuI32 (*create)(const char* name, void (*entry)(void* argument),
                    void* argument, CuU32* id);
    CuI32 (*spawn)(const char* name, void (*entry)(void* argument),
                   void* argument, CuU32* id);
    void (*yield)(void);
    void (*sleep)(CuU32 milliseconds);
    CuI32 (*exit)(CuU32 code);
} CuThreadVtable;

#endif /* CU_SERVICES_THREAD_H */
