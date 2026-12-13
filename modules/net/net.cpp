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
    packet->source = destination;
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
    if (g_api != 0 && CU_API_HAS(g_api, net_local_ipv4) &&
        g_api->net_local_ipv4 != 0) {
        return g_api->net_local_ipv4();
    }
    return 0;
}

CuU32 net_queued(void)
{
    return g_count;
}

CuI32 net_open_connection(CuU32 address, CuU32 port, CuU32* id)
{
    if (g_api == 0 || !CU_API_HAS(g_api, net_open) ||
        g_api->net_open == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->net_open(address, port, id);
}

CuI32 net_close_connection(CuU32 id)
{
    if (g_api == 0 || !CU_API_HAS(g_api, net_close) ||
        g_api->net_close == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->net_close(id);
}

CuI32 net_send_to(CuU32 id, const void* data, CuU32 length)
{
    if (g_api == 0 || !CU_API_HAS(g_api, net_send) ||
        g_api->net_send == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->net_send(id, data, length);
}

CuI32 net_receive_from(CuU32 id, void* buffer, CuU32 capacity,
                       CuU32* length)
{
    if (g_api == 0 || !CU_API_HAS(g_api, net_receive) ||
        g_api->net_receive == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->net_receive(id, buffer, capacity, length);
}

CuI32 net_ping(CuU32 address, CuU32 count, CuU32 timeout_ms,
               CuNetPingStats* stats)
{
    CuU32 sent = 0;
    CuU32 received = 0;
    CuU32 min_ms = 0;
    CuU32 max_ms = 0;
    CuU32 average_ms = 0;
    CuI32 status = CU_ERR_UNSUPPORTED;
    if (g_api == 0 || !CU_API_HAS(g_api, net_ping) ||
        g_api->net_ping == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    status = g_api->net_ping(address, count, timeout_ms, &sent, &received,
                             &min_ms, &max_ms, &average_ms);
    if (stats != 0) {
        stats->sent = sent;
        stats->received = received;
        stats->min_ms = min_ms;
        stats->max_ms = max_ms;
        stats->average_ms = average_ms;
    }
    return status;
}

CuU32 net_link_count(void)
{
    if (g_api != 0 && CU_API_HAS(g_api, net_links) &&
        g_api->net_links != 0) {
        return g_api->net_links();
    }
    return 0;
}

CuI32 net_configure(CuU32 address, CuU32 netmask, CuU32 gateway)
{
    if (g_api == 0 || !CU_API_HAS(g_api, net_configure) ||
        g_api->net_configure == 0) {
        return CU_ERR_UNSUPPORTED;
    }
    return g_api->net_configure(address, netmask, gateway);
}

CuI32 net_self_test(void)
{
    const CuU8 payload[4] = {'p', 'i', 'n', 'g'};
    CuU8 received[8];
    CuU32 length = 0;
    CuU32 source = 1;
    if (net_send(0x7F000001u, payload, 4) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (net_receive(received, sizeof(received), &length, &source) != CU_OK) {
        return CU_ERR_STATE;
    }
    if (length != 4 || source != 0x7F000001u) {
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
    if (g_api != 0 && CU_API_HAS(g_api, net_open) &&
        g_api->net_open != 0) {
        CuU32 connection = 0;
        CuU8 datagram[4] = {1, 2, 3, 4};
        if (net_open_connection(0x7F000001u, 9, &connection) != CU_OK) {
            return CU_ERR_STATE;
        }
        if (connection == 0) {
            return CU_ERR_STATE;
        }
        if (net_send_to(connection, datagram, sizeof(datagram)) != CU_OK) {
            (void)net_close_connection(connection);
            return CU_ERR_STATE;
        }
        if (net_close_connection(connection) != CU_OK) {
            return CU_ERR_STATE;
        }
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
    net_open_connection,
    net_close_connection,
    net_send_to,
    net_receive_from,
    net_ping,
    net_link_count,
    net_configure,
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
        g_api->log(CU_LOG_INFO, "cu.net: loopback and UDP/IP stack online");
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
