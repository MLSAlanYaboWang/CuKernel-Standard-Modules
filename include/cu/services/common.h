#ifndef CU_SERVICES_COMMON_H
#define CU_SERVICES_COMMON_H

#include "cu/abi.h"
#include "cu/kernel.h"

/*
 * Every Beta 1.1 service vtable starts with struct_size, abi_major and
 * abi_minor.  Consumers check those fields before touching a late entry.
 * The CuKernelApi layout is append-only, so a module must also check
 * api->struct_size before calling an entry added after ABI 1.0.
 */
#define CU_SERVICE_ABI_MAJOR 1u
#define CU_SERVICE_ABI_MINOR 1u

static inline CuBool cu_api_has(const CuKernelApi* api, CuU32 end_offset)
{
    return (api != 0 && api->struct_size >= end_offset) ? CU_TRUE : CU_FALSE;
}

#define CU_API_HAS(api, field)                                                \
    cu_api_has((api), (CuU32)(__builtin_offsetof(CuKernelApi, field) +        \
                              sizeof(((const CuKernelApi*)0)->field)))

static inline CuU32 cu_text_length(const char* text)
{
    CuU32 length = 0;
    if (text != 0) {
        while (text[length] != '\0') {
            ++length;
        }
    }
    return length;
}

static inline CuBool cu_text_equal(const char* left, const char* right)
{
    CuU32 index = 0;
    if (left == 0 || right == 0) {
        return CU_FALSE;
    }
    while (left[index] != '\0' && right[index] != '\0') {
        if (left[index] != right[index]) {
            return CU_FALSE;
        }
        ++index;
    }
    return (left[index] == '\0' && right[index] == '\0') ? CU_TRUE : CU_FALSE;
}

static inline void cu_text_copy(char* output, CuU32 capacity, const char* text)
{
    CuU32 index = 0;
    if (output == 0 || capacity == 0) {
        return;
    }
    if (text != 0) {
        while (index + 1 < capacity && text[index] != '\0') {
            output[index] = text[index];
            ++index;
        }
    }
    output[index] = '\0';
}

#endif /* CU_SERVICES_COMMON_H */
