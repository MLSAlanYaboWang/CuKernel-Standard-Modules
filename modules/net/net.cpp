#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/net.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

struct Packet {
    CuU32 source;
    CuU32 length;
    CuU8 data[CU_NET_PACKET_BYTES];
};

Packet g_queue[CU_NET_QUEUE_DEPTH];
CuU32 g_head = 0;
CuU32 g_count = 0;

CuI32 net_send(CuU32 destination, const void* data, CuU32 length)
{
    Packet* packet = 0;
    (void)destination;
    if (data == 0 && length != 0) {
        return CU_ERR_INVALID;
    }
    if (length > CU_NET_PACKET_BYTES) {
        return CU_ERR_BOUNDS;
    }
    if (g_count >= CU_NET_QUEUE_DEPTH) {
        return CU_ERR_BUSY;
    }
    packet = &g_queue[(g_head + g_count) % CU_NET_QUEUE_DEPTH];
    packet->source = 0;
    packet->length = length;
    for (CuU32 index = 0; index < length; ++index) {
        packet->data[index] = static_cast<const CuU8*>(data)[index];
    }
    ++g_count;
    return CU_OK;
}

CuI32 net_receive(void* buffer, CuU32 capacity, CuU32* length, CuU32* source)
{
    Packet* packet = 0;
    if (buffer == 0 || length == 0 || source == 0) {
        return CU_ERR_INVALID;
    }
    if (g_count == 0) {
        return CU_ERR_STATE;
    }
    packet = &g_queue[g_head];
    if (capacity < packet->length) {
        return CU_ERR_BOUNDS;
    }
    for (CuU32 index = 0; index < packet->length; ++index) {
        static_cast<CuU8*>(buffer)[index] = packet->data[index];
    }
    *length = packet->length;
    *source = packet->source;
    g_head = (g_head + 1) % CU_NET_QUEUE_DEPTH;
    --g_count;
    return CU_OK;
}

CuU32 net_address(void)
{
    return 0;
}

CuU32 net_queued(void)
{
    return g_count;
}

CuI32 net_self_test(void)
{
    const CuU8 payload[4] = {'p', 'i', 'n', 'g'};
    CuU8 received[8];
    CuU32 length = 0;
    CuU32 source = 1;
    if (net_address() != 0) {
        return CU_ERR_STATE;
    }
    if (net_send(0, payload, 4) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (net_receive(received, sizeof(received), &length, &source) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (length != 4 || source != 0) {
        return CU_ERR_STATE;
    }
    for (CuU32 index = 0; index < 4; ++index) {
        if (received[index] != payload[index]) {
            return CU_ERR_STATE;
        }
    }
    if (net_send(0, payload, CU_NET_PACKET_BYTES + 1) != CU_ERR_BOUNDS) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuNetVtable g_vtable = {
    sizeof(CuNetVtable),
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    net_send,
    net_receive,
    net_address,
    net_queued,
};

CuService g_service = {
    CU_NET_SERVICE_NAME,
    CU_SERVICE_ABI_MAJOR,
    CU_SERVICE_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    0,
    0,
    0,
};

CuI32 net_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    g_head = 0;
    g_count = 0;
    return CU_OK;
}

CuI32 net_start(void)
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
        g_api->log(CU_LOG_INFO, "cu.net: loopback queue online");
    }
    (void)cu_test_register(g_api, "cu.net", net_self_test);
    return CU_OK;
}

void net_stop(void)
{
}

void net_deinit(void)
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
    "cu.net",
    "1.1.0",
    CU_CAP_NET | CU_CAP_LOG,
    g_dependencies,
    1,
    net_init,
    net_start,
    net_stop,
    net_deinit,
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
