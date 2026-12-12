#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/log.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

constexpr CuU32 LOG_RECORDS = 32;
constexpr CuU32 LOG_TEXT_BYTES = 120;

struct LogRecord {
    CuU32 level;
    CuU32 length;
    char text[LOG_TEXT_BYTES];
};

static_assert(sizeof(LogRecord) == 128, "log record must be 128 bytes");
static_assert(sizeof(LogRecord) * LOG_RECORDS == 4096,
              "log ring must be exactly 4 KiB");

LogRecord g_ring[LOG_RECORDS];
CuU32 g_head = 0;
CuU32 g_used = 0;
CuU32 g_total = 0;

CuI32 log_emit(CuU32 level, const char* text)
{
    if (level > CU_LOG_FATAL) {
        return CU_ERR_INVALID;
    }
    LogRecord& record = g_ring[g_head];
    record.level = level;
    cu_text_copy(record.text, LOG_TEXT_BYTES, text);
    record.length = cu_text_length(record.text);
    g_head = (g_head + 1) % LOG_RECORDS;
    if (g_used < LOG_RECORDS) {
        ++g_used;
    }
    ++g_total;
    if (g_api != 0 && g_api->log != 0) {
        g_api->log(level, record.text);
    }
    return CU_OK;
}

CuU32 log_count(void)
{
    return g_total;
}

CuU32 log_dump(CuLogDumpCallback callback, void* context)
{
    CuU32 offered = 0;
    CuU32 index = 0;
    if (callback == 0) {
        return 0;
    }
    index = (g_head + LOG_RECORDS - g_used) % LOG_RECORDS;
    for (CuU32 offset = 0; offset < g_used; ++offset) {
        const LogRecord& record =
            g_ring[(index + offset) % LOG_RECORDS];
        callback(record.level, record.text, context);
        ++offered;
    }
    return offered;
}

CuI32 log_count_record(CuU32 level, const char* text, void* context)
{
    CuU32* seen = static_cast<CuU32*>(context);
    (void)level;
    (void)text;
    if (seen != 0) {
        ++(*seen);
    }
    return CU_OK;
}

CuI32 log_self_test(void)
{
    const CuU32 before = g_total;
    CuU32 seen = 0;
    if (log_emit(CU_LOG_DEBUG, "cu.log self-test") != CU_OK) {
        return CU_ERR_STATE;
    }
    if (g_total != before + 1) {
        return CU_ERR_STATE;
    }
    if (log_dump(log_count_record, &seen) != g_used || seen != g_used) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuLogVtable g_vtable = {
    sizeof(CuLogVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    log_emit,
    log_count,
    log_dump,
};

CuService g_service = {
    CU_LOG_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 log_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_head = 0;
    g_used = 0;
    g_total = 0;
    return CU_OK;
}

CuI32 log_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)log_emit(CU_LOG_INFO, "cu.log: ready");
    (void)cu_test_register(g_api, "cu.log", log_self_test);
    return CU_OK;
}

void log_stop(void)
{
}

void log_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.log",
    "1.1.0",
    CU_CAP_LOG,
    0,
    0,
    log_init,
    log_start,
    log_stop,
    log_deinit,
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
