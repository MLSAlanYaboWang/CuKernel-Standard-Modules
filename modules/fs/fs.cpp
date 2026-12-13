#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/fs.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

const CuU32 CU_O_ACCMODE_LOCAL = 3u;
const CuU32 CU_O_CREAT_LOCAL = 0x40u;
const CuU32 CU_O_TRUNC_LOCAL = 0x200u;
const CuU32 CU_O_APPEND_LOCAL = 0x400u;

struct Handle {
    CuBool used;
    CuU32 id;
    CuU32 flags;
    char path[280];
};

Handle g_handles[8];
CuU32 g_next_handle = 1;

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
    CuU64 size = 0;
    CuU32 type = 0;
    CuI32 status = CU_OK;
    if (path == 0 || handle == 0 || path[0] == '\0') {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, fs_stat) ||
        g_api->fs_stat == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    status = g_api->fs_stat(path, &size, &type);
    if (status != CU_OK) {
        if ((flags & CU_O_CREAT_LOCAL) == 0 || g_api->fs_write == 0) {
            return status;
        }
        status = g_api->fs_write(path, 0, 0, CU_FS_WRITE_TRUNCATE);
        if (status != CU_OK) {
            return status;
        }
    } else if (type == 2) {
        return CU_ERR_INVALID;
    }
    for (CuU32 index = 0; index < 8; ++index) {
        if (g_handles[index].used) {
            continue;
        }
        g_handles[index].used = CU_TRUE;
        g_handles[index].id = g_next_handle;
        g_handles[index].flags = flags;
        cu_text_copy(g_handles[index].path,
                     sizeof(g_handles[index].path), path);
        *handle = g_next_handle;
        if (g_next_handle == 0) {
            g_next_handle = 1;
        }
        ++g_next_handle;
        if (g_next_handle == 0) {
            g_next_handle = 1;
        }
        if ((flags & CU_O_TRUNC_LOCAL) != 0 &&
            CU_API_HAS(g_api, fs_truncate) && g_api->fs_truncate != 0) {
            (void)g_api->fs_truncate(path, 0);
        }
        (void)CU_O_ACCMODE_LOCAL;
        (void)CU_O_APPEND_LOCAL;
        return CU_OK;
    }
    return CU_ERR_NOMEM;
}

CuI32 fs_close(CuU32 handle)
{
    for (CuU32 index = 0; index < 8; ++index) {
        if (!g_handles[index].used) {
            continue;
        }
        if (g_handles[index].id == handle) {
            g_handles[index].used = CU_FALSE;
            g_handles[index].id = 0;
            g_handles[index].path[0] = '\0';
            return CU_OK;
        }
    }
    return CU_ERR_INVALID;
}

CuI32 fs_list(const char* path, void* buffer, CuU64 capacity, CuU64* size)
{
    if (path == 0 || (buffer == 0 && capacity != 0)) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, fs_list) ||
        g_api->fs_list == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->fs_list(path, buffer, capacity, size);
}

CuI32 fs_mkdir(const char* path)
{
    if (path == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, fs_mkdir) ||
        g_api->fs_mkdir == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->fs_mkdir(path);
}

CuI32 fs_remove(const char* path)
{
    if (path == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, fs_remove) ||
        g_api->fs_remove == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->fs_remove(path);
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
    if (g_api != 0 && CU_API_HAS(g_api, fs_mkdir) &&
        g_api->fs_mkdir != 0) {
        CuU32 handle = 0;
        const CuI32 created =
            g_api->fs_mkdir("/disk1/__cu_fs_selftest__");
        if (created != CU_OK && created != CU_ERR_IO &&
            created != CU_ERR_INVALID) {
            return CU_ERR_STATE;
        }
        if (fs_open("/disk1/__cu_fs_selftest__/probe", 0x40u, &handle) ==
            CU_OK) {
            (void)fs_close(handle);
        }
        if (g_api->fs_remove != 0) {
            (void)g_api->fs_remove("/disk1/__cu_fs_selftest__/probe");
            (void)g_api->fs_remove("/disk1/__cu_fs_selftest__");
        }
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
    for (CuU32 index = 0; index < 8; ++index) {
        g_handles[index].used = CU_FALSE;
    }
    g_next_handle = 1;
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
