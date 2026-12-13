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
    if (g_api == 0 || !CU_API_HAS(g_api, disk_count) ||
        g_api->disk_count == 0) {
        return 0;
    }
    return g_api->disk_count();
}

CuI32 disk_info(CuU32 index, CuDiskInfo* output)
{
    if (output == 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, disk_info) ||
        g_api->disk_info == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    output->index = index;
    output->sector_size = 0;
    output->sector_count = 0;
    output->flags = 0;
    output->name[0] = '\0';
    return g_api->disk_info(index, output->name, CU_DISK_NAME_BYTES,
                            &output->sector_count, &output->sector_size,
                            &output->flags);
}

CuI32 disk_read(CuU32 disk, CuU64 lba, void* buffer, CuU32 sectors)
{
    if (buffer == 0 && sectors != 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, disk_read) ||
        g_api->disk_read == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->disk_read(disk, lba, buffer, sectors);
}

CuI32 disk_write(CuU32 disk, CuU64 lba, const void* buffer, CuU32 sectors)
{
    if (buffer == 0 && sectors != 0) {
        return CU_ERR_INVALID;
    }
    if (g_api == 0 || !CU_API_HAS(g_api, disk_write) ||
        g_api->disk_write == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->disk_write(disk, lba, buffer, sectors);
}

CuI32 disk_self_test(void)
{
    CuDiskInfo info;
    CuU8 sector[512];
    const CuU32 count = disk_count();
    if (disk_info(count, &info) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    if (count == 0) {
        return CU_OK;
    }
    if (disk_info(0, &info) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (info.name[0] == '\0' || info.sector_size == 0) {
        return CU_ERR_STATE;
    }
    if (disk_read(0, 0, sector, 1) != CU_OK) {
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
        g_api->log(CU_LOG_INFO, "cu.disk: block device backend online");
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
