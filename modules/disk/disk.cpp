#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/disk.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuU32 disk_count(void)
{
    return 0;
}

CuI32 disk_info(CuU32 index, CuDiskInfo* output)
{
    (void)index;
    (void)output;
    return CU_ERR_INVALID;
}

CuI32 disk_read(CuU32 disk, CuU64 lba, void* buffer, CuU32 sectors)
{
    (void)disk;
    (void)lba;
    (void)buffer;
    (void)sectors;
    return CU_ERR_UNSUPPORTED;
}

CuI32 disk_write(CuU32 disk, CuU64 lba, const void* buffer, CuU32 sectors)
{
    (void)disk;
    (void)lba;
    (void)buffer;
    (void)sectors;
    return CU_ERR_UNSUPPORTED;
}

CuI32 disk_self_test(void)
{
    CuDiskInfo info;
    if (disk_count() != 0) {
        return CU_ERR_STATE;
    }
    if (disk_info(0, &info) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (disk_read(0, 0, 0, 0) != CU_ERR_UNSUPPORTED) {
        return CU_ERR_STATE;
    }
    if (disk_write(0, 0, 0, 0) != CU_ERR_UNSUPPORTED) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuDiskVtable g_vtable = {
    sizeof(CuDiskVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    disk_count,
    disk_info,
    disk_read,
    disk_write,
};

CuService g_service = {
    CU_DISK_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 disk_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 disk_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    if (g_api->log != 0) {
        g_api->log(CU_LOG_INFO, "cu.disk: proxy online (backend in 1.2)");
    }
    (void)cu_test_register(g_api, "cu.disk", disk_self_test);
    return CU_OK;
}

void disk_stop(void)
{
}

void disk_deinit(void)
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
    "cu.disk",
    "1.1.0",
    CU_CAP_DISK | CU_CAP_DRIVE | CU_CAP_LOG,
    g_dependencies,
    1,
    disk_init,
    disk_start,
    disk_stop,
    disk_deinit,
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
