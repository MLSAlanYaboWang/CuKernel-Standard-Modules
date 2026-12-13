#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/device.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

CuDeviceInfo g_devices[CU_DEVICE_MAX];
CuU32 g_count = 0;

CuI32 register_device_internal(const CuDeviceInfo* info)
{
    if (info == 0 || info->name[0] == '\0') {
        return CU_ERR_INVALID;
    }
    if (g_count >= CU_DEVICE_MAX) {
        return CU_ERR_NOMEM;
    }
    for (CuU32 index = 0; index < g_count; ++index) {
        if (cu_text_equal(g_devices[index].name, info->name)) {
            return CU_ERR_BUSY;
        }
    }
    g_devices[g_count] = *info;
    cu_text_copy(g_devices[g_count].name, CU_DEVICE_NAME_BYTES, info->name);
    g_devices[g_count].id = g_count;
    ++g_count;
    return CU_OK;
}

CuU32 device_count(void)
{
    return g_count;
}

CuI32 device_info(CuU32 index, CuDeviceInfo* output)
{
    if (output == 0 || index >= g_count) {
        return CU_ERR_INVALID;
    }
    *output = g_devices[index];
    return CU_OK;
}

CuI32 device_register(const CuDeviceInfo* info)
{
    return register_device_internal(info);
}

CuI32 device_self_test(void)
{
    CuDeviceInfo probe;
    CuDeviceInfo readback;
    CuI32 status = CU_ERR_STATE;

    probe.id = 0;
    probe.bus = 0;
    probe.class_code = 0;
    probe.vendor = 0;
    probe.device = 0;
    probe.flags = 0;
    cu_text_copy(probe.name, CU_DEVICE_NAME_BYTES, "cu.device.selftest");
    status = register_device_internal(&probe);
    if (status != CU_OK && status != CU_ERR_BUSY) {
        return CU_ERR_STATE;
    }
    if (device_count() == 0) {
        return CU_ERR_STATE;
    }
    if (device_info(0, &readback) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (device_info(device_count(), &readback) != CU_ERR_INVALID) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuDeviceVtable g_vtable = {
    sizeof(CuDeviceVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    device_count,
    device_info,
    device_register,
};

CuService g_service = {
    CU_DEVICE_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 device_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_count = 0;
    return CU_OK;
}

void discover_kernel_devices(void)
{
    CuU32 count = 0;
    if (g_api == 0 || !CU_API_HAS(g_api, device_count) ||
        g_api->device_count == 0) {
        return;
    }
    count = g_api->device_count();
    for (CuU32 index = 0; index < count && g_count < CU_DEVICE_MAX;
         ++index) {
        CuDeviceInfo info;
        CuU32 kind = 0;
        CuU64 size = 0;
        CuU32 flags = 0;
        info.id = index;
        info.bus = 0;
        info.vendor = 0;
        info.device = 0;
        info.name[0] = '\0';
        if (g_api->device_info == 0 ||
            g_api->device_info(index, info.name, CU_DEVICE_NAME_BYTES,
                                &kind, &size, &flags) != CU_OK) {
            continue;
        }
        info.class_code = kind;
        info.flags = flags;
        (void)register_device_internal(&info);
    }
}

CuI32 device_start(void)
{
    CuI32 status = CU_ERR_INVALID;
    if (g_api == 0 || g_api->service_publish == 0) {
        return CU_ERR_INVALID;
    }
    discover_kernel_devices();
    status = g_api->service_publish(&g_service);
    if (status != CU_OK) {
        return status;
    }
    if (g_api->log != 0) {
        g_api->log(CU_LOG_INFO, "cu.device: enumerated kernel devices");
    }
    (void)cu_test_register(g_api, "cu.device", device_self_test);
    return CU_OK;
}

void device_stop(void)
{
}

void device_deinit(void)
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
    "cu.device",
    "1.1.0",
    CU_CAP_DEVICE | CU_CAP_MMIO | CU_CAP_LOG,
    g_dependencies,
    1,
    device_init,
    device_start,
    device_stop,
    device_deinit,
    0,
};

} // namespace

/*
 * Weak discovery hook.  A platform discoverer or a test may call this symbol
 * to append a static device record; the Beta 1.1 core has no device RPC, so
 * the table starts empty.
 */
extern "C" __attribute__((weak)) CuI32 cu_device_register(const CuDeviceInfo* info)
{
    return register_device_internal(info);
}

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
