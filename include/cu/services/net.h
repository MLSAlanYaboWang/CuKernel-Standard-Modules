#ifndef CU_SERVICES_NET_H
#define CU_SERVICES_NET_H

#include "cu/services/common.h"

#define CU_NET_SERVICE_NAME "cu.net"
#define CU_NET_QUEUE_DEPTH 8u
#define CU_NET_PACKET_BYTES 256u

typedef struct CuNetPingStats {
    CuU32 sent;
    CuU32 received;
    CuU32 min_ms;
    CuU32 max_ms;
    CuU32 average_ms;
} CuNetPingStats;

/*
 * cu.net v1.  send()/receive()/queued() keep the bounded in-module loopback
 * queue; address() reports the IPv4 address assigned to the first link.
 * The Beta 1.2 extension adds real UDP connection handles and ICMP echo on
 * top of the kernel network stack.  Consumers check struct_size before using
 * the late entries.
 */
typedef struct CuNetVtable {
    CuU32 struct_size;
    CuU16 abi_major;
    CuU16 abi_minor;
    CuI32 (*send)(CuU32 destination, const void* data, CuU32 length);
    CuI32 (*receive)(void* buffer, CuU32 capacity, CuU32* length,
                     CuU32* source);
    CuU32 (*address)(void);
    CuU32 (*queued)(void);
    CuI32 (*open_connection)(CuU32 address, CuU32 port, CuU32* id);
    CuI32 (*close_connection)(CuU32 id);
    CuI32 (*send_to)(CuU32 id, const void* data, CuU32 length);
    CuI32 (*receive_from)(CuU32 id, void* buffer, CuU32 capacity,
                          CuU32* length);
    CuI32 (*ping)(CuU32 address, CuU32 count, CuU32 timeout_ms,
                  CuNetPingStats* stats);
    CuU32 (*link_count)(void);
    CuI32 (*configure)(CuU32 address, CuU32 netmask, CuU32 gateway);
} CuNetVtable;

#endif /* CU_SERVICES_NET_H */
