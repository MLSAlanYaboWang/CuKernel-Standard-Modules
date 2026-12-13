#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/loader.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuU8 g_buffer[CU_LOADER_BUFFER_BYTES];

CuU32 read_magic(const CuU8* data)
{
    return (CuU32)data[0] | ((CuU32)data[1] << 8) |
           ((CuU32)data[2] << 16) | ((CuU32)data[3] << 24);
}

CuI32 loader_validate(const char* path, CuLoaderImageInfo* output)
{
    CuU64 size = 0;
    CuU32 magic = 0;
    CuU32 type = 0;
    CuI32 status = CU_ERR_IO;
    CuU8* buffer = 0;
    if (path == 0 || output == 0) {
        return CU_ERR_INVALID;
    }
    output->size = 0;
    output->magic = 0;
    output->format = CU_LOADER_FORMAT_UNKNOWN;
    if (g_api == 0 || !CU_API_HAS(g_api, fs_stat) ||
        g_api->fs_stat == 0 || !CU_API_HAS(g_api, fs_read) ||
        g_api->fs_read == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    status = g_api->fs_stat(path, &size, &type);
    if (status != CU_OK) {
        return status;
    }
    if (type != 1 || size < 4) {
        return CU_ERR_FORMAT;
    }
    if (size > 8ull * 1024ull * 1024ull) {
        return CU_ERR_BOUNDS;
    }
    if (CU_API_HAS(g_api, alloc) && g_api->alloc != 0) {
        buffer = (CuU8*)g_api->alloc(size, 16);
    }
    if (buffer == 0) {
        if (size > CU_LOADER_BUFFER_BYTES) {
            return CU_ERR_NOMEM;
        }
        buffer = g_buffer;
    }
    status = g_api->fs_read(path, buffer, size, &size);
    if (status != CU_OK) {
        if (buffer != g_buffer && g_api->free != 0) {
            g_api->free(buffer);
        }
        return status;
    }
    output->size = size;
    magic = read_magic(buffer);
    output->magic = magic;
    if (buffer != g_buffer && g_api->free != 0) {
        g_api->free(buffer);
    }
    if (magic == CU_LOADER_MAGIC_CUEX) {
        output->format = CU_LOADER_FORMAT_CUEX;
        return CU_OK;
    }
    if (magic == CU_LOADER_MAGIC_POEX) {
        output->format = CU_LOADER_FORMAT_POEX;
        return CU_OK;
    }
    return CU_ERR_FORMAT;
}

CuI32 loader_inspect(const char* path, CuLoaderImageInfo* output)
{
    return loader_validate(path, output);
}

CuI32 loader_run(const char* path, const char* const* arguments,
                 CuU32 argument_count)
{
    CuU32 id = 0;
    CuI32 status = 0;
    if (path == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, process_spawn) ||
        g_api->process_spawn == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    if (g_api->process_spawn(path, arguments, argument_count, &id) != CU_OK) {
        return CU_ERR_IO;
    }
    if (CU_API_HAS(g_api, process_wait) && g_api->process_wait != 0) {
        if (g_api->process_wait(id, &status) != CU_OK) {
            return CU_ERR_IO;
        }
    }
    return status;
}

CuI32 loader_self_test(void)
{
    CuLoaderImageInfo info;
    if (loader_validate(0, &info) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (loader_validate("cu.loader.selftest", 0) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (loader_run(0, 0, 0) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuLoaderVtable g_vtable = {
    sizeof(CuLoaderVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    loader_validate,
    loader_inspect,
    loader_run,
};

CuService g_service = {
    CU_LOADER_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 loader_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 loader_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    (void)cu_test_register(g_api, "cu.loader", loader_self_test);
    return CU_OK;
}

void loader_stop(void)
{
}

void loader_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.loader",
    "1.1.0",
    CU_CAP_LOADER | CU_CAP_MEMORY,
    0,
    0,
    loader_init,
    loader_start,
    loader_stop,
    loader_deinit,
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
