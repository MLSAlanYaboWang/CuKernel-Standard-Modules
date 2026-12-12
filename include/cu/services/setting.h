#ifndef CU_SERVICES_SETTING_H
#define CU_SERVICES_SETTING_H

#include "cu/services/common.h"

#define CU_SETTING_SERVICE_NAME "cu.setting"

/*
 * cu.setting v1.  get()/set() forward to api->setting_get/setting_set, which
 * read and rewrite /system/settings.cfg immediately.  flush() therefore has
 * nothing to do in Beta 1.1 and returns CU_OK once the API is present.
 */
typedef struct CuSettingVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*get)(const char* key, char* output, CuU32 capacity);
    CuI32 (*set)(const char* key, const char* value);
    CuI32 (*flush)(void);
} CuSettingVtable;

#endif /* CU_SERVICES_SETTING_H */
