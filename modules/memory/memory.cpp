#include "cu/capability.h"
#include "cu/memory.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/test.h"

namespace {

const CuKernelApi* g_api = nullptr;
CuModuleSelf* g_self = nullptr;

// The AMD64 boot heap lives in kernel BSS, so the module can take the region
// directly above the higher-half map.  AArch64 keeps an in-kernel heap at
// 0xFFFFFFFFC0400000 until CuMemory binds; the module uses a separate
// 64 MiB window so the two heaps never overlap.
#if defined(__aarch64__)
constexpr CuU64 HEAP_VIRTUAL_BASE = 0xFFFFFFFFC8000000ull;
#else
constexpr CuU64 HEAP_VIRTUAL_BASE = 0xFFFFFFFFC0400000ull;
#endif
constexpr CuUsize HEAP_CAPACITY = 64ull * 1024ull * 1024ull;
constexpr CuUsize HEAP_ALIGNMENT = 16;
constexpr CuUsize GROWTH_BYTES = 64ull * 1024ull;
constexpr CuUsize BLOCK_FREE_FLAG = 1;
constexpr CuUsize MIN_BLOCK_PAYLOAD = HEAP_ALIGNMENT;

struct Block {
    CuUsize size_and_flags;
    Block* next_free;
};

constexpr CuUsize BLOCK_HEADER_SIZE = sizeof(Block);
constexpr CuUsize MIN_BLOCK_SIZE = BLOCK_HEADER_SIZE + MIN_BLOCK_PAYLOAD;

Block* g_free_list = nullptr;
CuU64 g_heap_top = HEAP_VIRTUAL_BASE;
CuUsize g_mapped_bytes = 0;
CuUsize g_used_payload = 0;
CuUsize g_allocated_blocks = 0;
CuUsize g_allocation_count = 0;
bool g_initialized = false;

constexpr CuUsize round_up(CuUsize value, CuUsize alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

using CuUptr = unsigned long long;

CuUsize block_size(const Block* block)
{
    return block->size_and_flags & ~BLOCK_FREE_FLAG;
}

CuUptr block_address(const Block* block)
{
    return reinterpret_cast<CuUptr>(block);
}

void* block_payload(Block* block)
{
    return reinterpret_cast<void*>(block_address(block) + BLOCK_HEADER_SIZE);
}

void insert_free_block(Block* block)
{
    Block* previous = nullptr;
    Block* current = g_free_list;
    const CuUptr address = block_address(block);

    while (current != nullptr && block_address(current) < address) {
        previous = current;
        current = current->next_free;
    }

    block->next_free = current;
    if (previous != nullptr) {
        previous->next_free = block;
    } else {
        g_free_list = block;
    }

    if (previous != nullptr &&
        block_address(previous) + block_size(previous) == address) {
        previous->size_and_flags =
            (block_size(previous) + block_size(block)) | BLOCK_FREE_FLAG;
        previous->next_free = block->next_free;
        block = previous;
    }

    Block* following = block->next_free;
    if (following != nullptr &&
        block_address(block) + block_size(block) == block_address(following)) {
        block->size_and_flags =
            (block_size(block) + block_size(following)) | BLOCK_FREE_FLAG;
        block->next_free = following->next_free;
    }
}

Block* take_free_block(CuUsize needed)
{
    Block* previous = nullptr;
    Block* block = g_free_list;

    while (block != nullptr) {
        const CuUsize total = block_size(block);
        if (total >= needed) {
            Block* following = block->next_free;
            if (total - needed >= MIN_BLOCK_SIZE) {
                Block* remainder =
                    reinterpret_cast<Block*>(block_address(block) + needed);
                remainder->size_and_flags =
                    (total - needed) | BLOCK_FREE_FLAG;
                remainder->next_free = following;
                if (previous != nullptr) {
                    previous->next_free = remainder;
                } else {
                    g_free_list = remainder;
                }
                block->size_and_flags = needed;
            } else {
                if (previous != nullptr) {
                    previous->next_free = following;
                } else {
                    g_free_list = following;
                }
                block->size_and_flags = total;
            }

            block->next_free = nullptr;
            ++g_allocated_blocks;
            g_used_payload += block_size(block) - BLOCK_HEADER_SIZE;
            return block;
        }

        previous = block;
        block = block->next_free;
    }
    return nullptr;
}

bool grow(CuUsize minimum)
{
    if (g_api == nullptr || g_api->alloc_frame == nullptr ||
        g_api->map_page == nullptr) {
        return false;
    }
    const CuUsize used = static_cast<CuUsize>(g_heap_top - HEAP_VIRTUAL_BASE);
    const CuUsize remaining = HEAP_CAPACITY - used;
    if (minimum > remaining) {
        return false;
    }

    CuUsize chunk = minimum > GROWTH_BYTES ? minimum : GROWTH_BYTES;
    chunk = round_up(chunk, CU_PAGE_SIZE);
    if (chunk > remaining) {
        chunk = round_up(minimum, CU_PAGE_SIZE);
    }
    if (chunk > remaining) {
        return false;
    }

    const CuU64 start = g_heap_top;
    CuUsize mapped = 0;
    while (mapped < chunk) {
        const CuU64 frame = g_api->alloc_frame();
        if (frame == 0) {
            return false;
        }
        if (g_api->map_page(start + mapped, frame,
                            CU_PAGE_PRESENT | CU_PAGE_WRITABLE) != CU_OK) {
            g_api->free_frame(frame);
            return false;
        }
        char* page = reinterpret_cast<char*>(
            static_cast<unsigned long long>(start + mapped));
        for (CuUsize index = 0; index < CU_PAGE_SIZE; ++index) {
            page[index] = 0;
        }
        mapped += CU_PAGE_SIZE;
    }

    g_heap_top += chunk;
    g_mapped_bytes += chunk;

    Block* block = reinterpret_cast<Block*>(static_cast<CuUptr>(start));
    block->size_and_flags = chunk | BLOCK_FREE_FLAG;
    block->next_free = nullptr;
    insert_free_block(block);
    return true;
}

void* heap_alloc(CuU64 size, CuU64 alignment)
{
    (void)alignment;
    if (!g_initialized || size == 0 ||
        size > HEAP_CAPACITY - BLOCK_HEADER_SIZE) {
        return nullptr;
    }

    const CuUsize needed = round_up(static_cast<CuUsize>(size) +
                                    BLOCK_HEADER_SIZE, HEAP_ALIGNMENT);
    for (;;) {
        Block* block = take_free_block(needed);
        if (block != nullptr) {
            ++g_allocation_count;
            return block_payload(block);
        }
        if (!grow(needed)) {
            return nullptr;
        }
    }
}

void heap_free(void* pointer)
{
    if (!g_initialized || pointer == nullptr) {
        return;
    }

    const unsigned long long base = HEAP_VIRTUAL_BASE;
    const unsigned long long address =
        reinterpret_cast<unsigned long long>(pointer);
    if ((address & (HEAP_ALIGNMENT - 1)) != 0 ||
        address < base + BLOCK_HEADER_SIZE ||
        address >= static_cast<unsigned long long>(g_heap_top)) {
        return;
    }

    Block* block = reinterpret_cast<Block*>(address - BLOCK_HEADER_SIZE);
    if ((block->size_and_flags & BLOCK_FREE_FLAG) != 0) {
        return;
    }

    const CuUsize total = block_size(block);
    if (total < MIN_BLOCK_SIZE || (total & (HEAP_ALIGNMENT - 1)) != 0) {
        return;
    }
    const CuUsize offset = static_cast<CuUsize>(address - base);
    if (total - BLOCK_HEADER_SIZE >
        static_cast<CuUsize>(g_heap_top - HEAP_VIRTUAL_BASE) - offset) {
        return;
    }

    g_used_payload -= total - BLOCK_HEADER_SIZE;
    if (g_allocated_blocks != 0) {
        --g_allocated_blocks;
    }
    block->size_and_flags = total | BLOCK_FREE_FLAG;
    block->next_free = nullptr;
    insert_free_block(block);
}

CuI32 heap_statistics(CuHeapStatistics* out)
{
    if (out == nullptr) {
        return CU_ERR_INVALID;
    }
    *out = CuHeapStatistics{};
    out->virtual_base = HEAP_VIRTUAL_BASE;
    out->mapped_bytes = g_mapped_bytes;
    out->used_bytes = g_used_payload;
    out->allocated_blocks = g_allocated_blocks;
    out->allocation_count = g_allocation_count;
    for (const Block* block = g_free_list; block != nullptr;
         block = block->next_free) {
        const CuUsize payload = block_size(block) - BLOCK_HEADER_SIZE;
        out->free_bytes += payload;
        ++out->free_blocks;
        if (payload > out->largest_free) {
            out->largest_free = payload;
        }
    }
    return CU_OK;
}

CuI32 memory_self_test(void)
{
    CuHeapStatistics before;
    CuHeapStatistics after;
    if (heap_statistics(&before) != CU_OK) {
        return CU_ERR_STATE;
    }
    void* first = heap_alloc(64, 16);
    void* second = heap_alloc(4096, 16);
    if (first == 0 || second == 0 || first == second) {
        return CU_ERR_STATE;
    }
    if (heap_statistics(&after) != CU_OK || after.mapped_bytes == 0 ||
        after.allocated_blocks < before.allocated_blocks + 2) {
        return CU_ERR_STATE;
    }
    heap_free(first);
    heap_free(second);
    if (heap_statistics(&after) != CU_OK ||
        after.allocated_blocks != before.allocated_blocks ||
        after.used_bytes != before.used_bytes) {
        return CU_ERR_STATE;
    }
    return CU_OK;
}

const CuMemoryVtable g_vtable = {
    sizeof(CuMemoryVtable),
    heap_alloc,
    heap_free,
    heap_statistics,
};

CuService g_service = {
    "cu.memory",
    CU_ABI_MAJOR,
    CU_ABI_MINOR,
    sizeof(CuService),
    &g_vtable,
    nullptr,
    0,
    0,
};

CuI32 memory_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    if (api == nullptr || api->alloc_frame == nullptr ||
        api->free_frame == nullptr || api->map_page == nullptr) {
        return CU_ERR_UNSUPPORTED;
    }
    g_free_list = nullptr;
    g_heap_top = HEAP_VIRTUAL_BASE;
    g_mapped_bytes = 0;
    g_used_payload = 0;
    g_allocated_blocks = 0;
    g_allocation_count = 0;
    g_initialized = true;
    if (api->log != nullptr) {
        api->log(CU_LOG_INFO, "cu.memory: heap online");
    }
    return CU_OK;
}

CuI32 memory_start(void)
{
    if (g_api == nullptr || g_api->service_publish == nullptr) {
        return CU_ERR_INVALID;
    }
    const CuI32 status = g_api->service_publish(&g_service);
    if (status == CU_OK) {
        (void)cu_test_register(g_api, "cu.memory", memory_self_test);
    }
    return status;
}

void memory_stop(void)
{
    g_initialized = false;
}

void memory_deinit(void)
{
    g_initialized = false;
    g_api = nullptr;
    g_self = nullptr;
}

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_ABI_MAJOR,
    CU_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "cu.memory",
    "0.1.0",
    CU_CAP_MEMORY | CU_CAP_LOG,
    nullptr,
    0,
    memory_init,
    memory_start,
    memory_stop,
    memory_deinit,
    nullptr,
};

} // namespace

extern "C" const CuModuleDescriptor* cu_module_load(const CuKernelApi* api,
                                                    CuModuleSelf* self)
{
    if (api == nullptr || self == nullptr ||
        api->abi_major != CU_ABI_MAJOR) {
        return nullptr;
    }
    g_api = api;
    g_self = self;
    return &g_descriptor;
}
