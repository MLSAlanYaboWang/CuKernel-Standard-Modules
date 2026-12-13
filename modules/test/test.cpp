#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

struct TestEntry {
    CuTestFunction function;
    char name[CU_TEST_NAME_BYTES];
};

TestEntry g_tests[CU_TEST_MAX];
CuU32 g_count = 0;

CuI32 test_register(const char* name, CuTestFunction function)
{
    if (name == 0 || name[0] == '\0' || function == 0) {
        return CU_ERR_INVALID;
    }
    for (CuU32 index = 0; index < g_count; ++index) {
        if (cu_text_equal(g_tests[index].name, name)) {
            return CU_ERR_BUSY;
        }
    }
    if (g_count >= CU_TEST_MAX) {
        return CU_ERR_NOMEM;
    }
    cu_text_copy(g_tests[g_count].name, CU_TEST_NAME_BYTES, name);
    g_tests[g_count].function = function;
    ++g_count;
    return CU_OK;
}

CuU32 test_count(void)
{
    return g_count;
}

const char* test_name(CuU32 index)
{
    return index < g_count ? g_tests[index].name : 0;
}

void append_text(char* output, CuU32 capacity, CuU32* position, const char* text)
{
    CuU32 index = 0;
    if (text == 0) {
        return;
    }
    while (text[index] != '\0' && *position + 1 < capacity) {
        output[*position] = text[index];
        ++(*position);
        ++index;
    }
    output[*position] = '\0';
}

CuI32 test_run_all(CuU32* passed, CuU32* failed)
{
    CuU32 pass_count = 0;
    CuU32 fail_count = 0;
    const CuU32 limit = g_count;

    /* Run the core registry first.  Modules loaded before cu.test publish
       their self-tests there, so this is the release-wide set. */
    if (g_api != 0 && CU_API_HAS(g_api, test_run_all) &&
        g_api->test_run_all != 0) {
        (void)g_api->test_run_all(&pass_count, &fail_count);
    }

    for (CuU32 index = 0; index < limit; ++index) {
        char message[96];
        CuU32 position = 0;
        const CuI32 status = g_tests[index].function();
        message[0] = '\0';
        append_text(message, sizeof(message), &position, "[test] ");
        append_text(message, sizeof(message), &position, g_tests[index].name);
        if (status == CU_OK) {
            ++pass_count;
            append_text(message, sizeof(message), &position, ": PASS");
            if (g_api != 0 && g_api->log != 0) {
                g_api->log(CU_LOG_INFO, message);
            }
        } else {
            ++fail_count;
            append_text(message, sizeof(message), &position, ": FAIL");
            if (g_api != 0 && g_api->log != 0) {
                g_api->log(CU_LOG_ERROR, message);
            }
        }
    }

    if (g_api != 0 && g_api->log != 0) {
        char summary[96];
        CuU32 position = 0;
        summary[0] = '\0';
        append_text(summary, sizeof(summary), &position, "[test] ");
        /* Two decimal counters without a printf implementation. */
        char digits[16];
        CuU32 digit_count = 0;
        CuU32 value = pass_count;
        do {
            digits[digit_count++] = static_cast<char>('0' + (value % 10));
            value /= 10;
        } while (value != 0 && digit_count < sizeof(digits));
        while (digit_count != 0) {
            const char one[2] = {digits[--digit_count], '\0'};
            append_text(summary, sizeof(summary), &position, one);
        }
        append_text(summary, sizeof(summary), &position, " passed, ");
        digit_count = 0;
        value = fail_count;
        do {
            digits[digit_count++] = static_cast<char>('0' + (value % 10));
            value /= 10;
        } while (value != 0 && digit_count < sizeof(digits));
        while (digit_count != 0) {
            const char one[2] = {digits[--digit_count], '\0'};
            append_text(summary, sizeof(summary), &position, one);
        }
        append_text(summary, sizeof(summary), &position, " failed");
        g_api->log(fail_count == 0 ? CU_LOG_INFO : CU_LOG_ERROR, summary);
    }

    if (passed != 0) {
        *passed = pass_count;
    }
    if (failed != 0) {
        *failed = fail_count;
    }
    return CU_OK;
}

CuI32 test_self_test(void)
{
    if (g_count == 0) {
        return CU_ERR_STATE;
    }
    if (test_name(0) == 0 || test_name(g_count) != 0) {
        return CU_ERR_STATE;
    }
    if (g_tests[0].function == 0) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuTestVtable g_vtable = {
    sizeof(CuTestVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    test_register,
    test_count,
    test_run_all,
    test_name,
};

CuService g_service = {
    CU_TEST_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 test_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_count = 0;
    return CU_OK;
}

CuI32 test_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)test_register("cu.test", test_self_test);
    if (g_api->log != 0) {
        g_api->log(CU_LOG_INFO, "cu.test: registry ready");
    }
    return CU_OK;
}

void test_stop(void)
{
}

void test_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const char* const g_dependencies[] = {"cu.log"};

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.test",
    "1.1.0",
    CU_CAP_TEST | CU_CAP_LOG,
    g_dependencies,
    1,
    test_init,
    test_start,
    test_stop,
    test_deinit,
    0,
};

} // namespace

extern "C" const CuModuleDescriptor* cu_module_load(const CuKernelApi* api,
                                                    CuModuleSelf* self)
{
    if (api == 0 || self == 0 || api->abi_major != CU_ABI_MAJOR) {
        return 0;
    }
    g_api = api;
    g_self = self;
    return &g_descriptor;
}
