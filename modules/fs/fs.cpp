#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/fs.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuI32 fs_read(const char* path, void* buffer, CuU64 capacity, CuU64* size)
{
    if (path == 0 || buffer == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, fs_read) || g_api->fs_read == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->fs_read(path, buffer, capacity, size);
}

CuI32 fs_write(const char* path, const void* buffer, CuU64 size, CuU32 flags)
{
    if (path == 0 || (buffer == 0 && size != 0)) {
        return CU_ERR_INVALID;
    }
    if (flags != CU_FS_WRITE_TRUNCATE && flags != CU_FS_WRITE_APPEND) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, fs_write) || g_api->fs_write == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->fs_write(path, buffer, size, flags);
}

CuI32 fs_open(const char* path, CuU32 flags, CuU32* handle)
{
    (void)path;
    (void)flags;
    (void)handle;
    return CU_ERR_UNSUPPORTED;
}

CuI32 fs_close(CuU32 handle)
{
    (void)handle;
    return CU_ERR_UNSUPPORTED;
}

CuI32 fs_list(const char* path, void* buffer, CuU64 capacity, CuU64* size)
{
    (void)path;
    (void)buffer;
    (void)capacity;
    (void)size;
    return CU_ERR_UNSUPPORTED;
}

CuI32 fs_mkdir(const char* path)
{
    (void)path;
    return CU_ERR_UNSUPPORTED;
}

CuI32 fs_remove(const char* path)
{
    (void)path;
    return CU_ERR_UNSUPPORTED;
}

CuI32 fs_self_test(void)
{
    char buffer[8];
    CuU64 size = 0;
    if (fs_read(0, buffer, sizeof(buffer), &size) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (fs_write("cu.fs.selftest", 0, 1, CU_FS_WRITE_TRUNCATE) !=
        CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (fs_write("cu.fs.selftest", buffer, 0, 7) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (fs_open("cu.fs.selftest", 0, 0) != CU_ERR_UNSUPPORTED) {
        return CU_ERR_STATE;
    }
    if (fs_list("/", 0, 0, 0) != CU_ERR_UNSUPPORTED ||
        fs_mkdir("/cu-fs-selftest") != CU_ERR_UNSUPPORTED ||
        fs_remove("/cu-fs-selftest") != CU_ERR_UNSUPPORTED) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuFsVtable g_vtable = {
    sizeof(CuFsVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    fs_read,
    fs_write,
    fs_open,
    fs_close,
    fs_list,
    fs_mkdir,
    fs_remove,
};

CuService g_service = {
    CU_FS_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 fs_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 fs_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.fs", fs_self_test);
    return CU_OK;
}

void fs_stop(void)
{
}

void fs_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.fs",
    "1.1.0",
    CU_CAP_FS | CU_CAP_DISK,
    0,
    0,
    fs_init,
    fs_start,
    fs_stop,
    fs_deinit,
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
