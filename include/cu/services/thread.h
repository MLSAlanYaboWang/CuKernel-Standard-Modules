#ifndef CU_SERVICES_THREAD_H
#define CU_SERVICES_THREAD_H

#include "cu/services/common.h"

#define CU_THREAD_SERVICE_NAME "cu.thread"
#define CU_THREAD_MAX_NAMES 32u
#define CU_THREAD_NAME_BYTES 32u

/*
 * cu.thread v1.
 *
 * create()/spawn() start a kernel thread that runs entry(argument); yield()
 * is a cooperative scheduling point, sleep() blocks on the platform timer,
 * and exit() terminates the current thread.  register_self(), count() and
 * name() keep the named-context registry.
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
