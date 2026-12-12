#ifndef CU_SERVICES_NET_H
#define CU_SERVICES_NET_H

#include "cu/services/common.h"

#define CU_NET_SERVICE_NAME "cu.net"
#define CU_NET_QUEUE_DEPTH 8u
#define CU_NET_PACKET_BYTES 256u

/*
 * cu.net v1 loopback queue.  send() copies a datagram into a bounded
 * in-module queue and receive() pops the oldest packet.  address() reports 0
 * because no link-layer address is assigned in Beta 1.1.  The real network
 * backend follows with the socket RPC in 1.2.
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
} CuNetVtable;

#endif /* CU_SERVICES_NET_H */
