#include "cu/capability.h"
#include "cu/module.h"
#include "cu/service.h"
#include "cu/services/common.h"

namespace {

const CuKernelApi* g_api = 0;
CuModuleSelf* g_self = 0;

constexpr CuU32 PATH_BYTES = 256;
constexpr CuU32 LIST_BYTES = 64 * 1024;
constexpr CuU32 MAX_DEPTH = 8;

void print(const char* text)
{
    if (g_api != 0 && g_api->console_write != 0) {
        g_api->console_write(text);
    }
}

void print_line(const char* text)
{
    print(text);
    print("\n");
}

void print_status(const char* label, CuI32 status)
{
    print(label);
    print(" status=");
    char digits[16];
    CuU32 value = status < 0 ? static_cast<CuU32>(-status) : static_cast<CuU32>(status);
    CuU32 count = 0;
    do {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value != 0);
    if (status < 0) {
        print("-");
    }
    while (count != 0) {
        char one[2] = {digits[--count], '\0'};
        print(one);
    }
    print("\n");
}

CuU32 text_length(const char* text)
{
    CuU32 length = 0;
    while (text != 0 && text[length] != '\0') {
        ++length;
    }
    return length;
}

void build_path(char* output, CuU32 capacity, const char* left,
                const char* right)
{
    CuU32 position = 0;
    for (CuU32 index = 0; left[index] != '\0' && position + 1 < capacity;
         ++index) {
        output[position++] = left[index];
    }
    if (position != 0 && output[position - 1] != '/' &&
        position + 1 < capacity) {
        output[position++] = '/';
    }
    for (CuU32 index = 0; right[index] != '\0' && position + 1 < capacity;
         ++index) {
        output[position++] = right[index];
    }
    output[position] = '\0';
}

bool read_line(char* buffer, CuU32 capacity)
{
    if (g_api == 0 || !CU_API_HAS(g_api, console_read_line) ||
        g_api->console_read_line == 0) {
        return false;
    }
    const CuI32 result = g_api->console_read_line(buffer, capacity);
    return result >= 0;
}

CuU32 parse_u32(const char* text)
{
    CuU32 value = 0;
    for (CuU32 index = 0; text[index] >= '0' && text[index] <= '9'; ++index) {
        value = value * 10 + static_cast<CuU32>(text[index] - '0');
    }
    return value;
}

CuU32 volume_for_device(CuU32 device_index)
{
    CuU32 volume = 0;
    for (CuU32 index = 0; index < device_index; ++index) {
        char name[48];
        CuU64 sectors = 0;
        CuU32 sector_size = 0;
        CuU32 flags = 0;
        name[0] = '\0';
        if (g_api->disk_info(index, name, sizeof(name), &sectors,
                             &sector_size, &flags) == CU_OK &&
            (flags & 1) == 0) {
            ++volume;
        }
    }
    return volume;
}

bool copy_file(const char* source, const char* destination)
{
    CuU64 size = 0;
    CuU32 type = 0;
    if (g_api->fs_stat(source, &size, &type) != CU_OK) {
        print_line("  stat failed");
        return false;
    }
    if (size > 8ull * 1024 * 1024) {
        print_line("  file too large");
        return false;
    }
    void* buffer = size != 0 ? g_api->alloc(size, 16) : 0;
    CuU64 read = 0;
    if (size != 0) {
        if (buffer == 0) {
            print_line("  alloc failed");
            return false;
        }
        if (g_api->fs_read(source, buffer, size, &read) != CU_OK ||
            read != size) {
            print_line("  read failed");
            g_api->free(buffer);
            return false;
        }
    }
    const CuI32 status = g_api->fs_write(destination, buffer, read, 0);
    if (buffer != 0) {
        g_api->free(buffer);
    }
    if (status != CU_OK) {
        print_status("  write failed", status);
    }
    return status == CU_OK;
}

bool copy_tree(const char* source, const char* destination, CuU32 depth)
{
    if (depth > MAX_DEPTH) {
        return false;
    }
    void* listing = g_api->alloc(LIST_BYTES, 16);
    if (listing == 0) {
        return false;
    }
    CuU64 used = 0;
    const CuI32 listed = g_api->fs_list(source, listing, LIST_BYTES, &used);
    if (listed != CU_OK) {
        g_api->free(listing);
        return false;
    }
    const CuU8* bytes = static_cast<const CuU8*>(listing);
    CuU64 position = 0;
    while (position + 4 <= used) {
        const CuU16 length = static_cast<CuU16>(bytes[position]) |
                             static_cast<CuU16>(bytes[position + 1] << 8);
        const CuU8 type = bytes[position + 2];
        position += 4;
        if (position + length > used) {
            break;
        }
        char name[128];
        CuU32 copy = length < sizeof(name) - 1 ? length : sizeof(name) - 1;
        for (CuU32 index = 0; index < copy; ++index) {
            name[index] = static_cast<char>(bytes[position + index]);
        }
        name[copy] = '\0';
        position += length;
        if (cu_text_equal(name, ".") || cu_text_equal(name, "..")) {
            continue;
        }
        char source_path[PATH_BYTES];
        char target_path[PATH_BYTES];
        build_path(source_path, sizeof(source_path), source, name);
        build_path(target_path, sizeof(target_path), destination, name);
        if (type == 2) {
            // A directory may already exist on a re-run; fs_write reports a
            // real failure later if the target is still unusable.
            (void)g_api->fs_mkdir(target_path);
            if (!copy_tree(source_path, target_path, depth + 1)) {
                g_api->free(listing);
                return false;
            }
        } else if (type == 1) {
            if (!copy_file(source_path, target_path)) {
                print("copy failed: ");
                print(source_path);
                print(" -> ");
                print_line(target_path);
                g_api->free(listing);
                return false;
            }
        }
    }
    g_api->free(listing);
    return true;
}

CuI32 run_installer(void)
{
    if (g_api == 0) {
        return CU_ERR_STATE;
    }
    if (!CU_API_HAS(g_api, fs_format) || g_api->fs_format == 0 ||
        !CU_API_HAS(g_api, fs_mount) || g_api->fs_mount == 0) {
        print_line("CuInstaller: kernel API is too old");
        return CU_ERR_UNSUPPORTED;
    }

    print_line("");
    print_line("CuInstaller 1.2.0");
    print_line("=================");
    print_line("Disks:");
    const CuU32 disks = g_api->disk_count();
    for (CuU32 index = 0; index < disks; ++index) {
        char name[48];
        CuU64 sectors = 0;
        CuU32 sector_size = 0;
        CuU32 flags = 0;
        name[0] = '\0';
        if (g_api->disk_info(index, name, sizeof(name), &sectors,
                             &sector_size, &flags) != CU_OK) {
            continue;
        }
        print("  ");
        char number[16];
        CuU32 value = index;
        CuU32 count = 0;
        do {
            number[count++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);
        while (count != 0) {
            char one[2] = {number[--count], '\0'};
            print(one);
        }
        print("  ");
        print(name);
        print((flags & 1) != 0 ? " (boot)" : " (data)");
        print((flags & 2) != 0 ? " rw\n" : " ro\n");
    }

    char line[64];
    print("Target disk index (blank cancels): ");
    if (!read_line(line, sizeof(line)) || line[0] == '\0') {
        print_line("Cancelled.");
        return CU_ERR_STATE;
    }
    const CuU32 target = parse_u32(line);
    if (target >= disks) {
        print_line("Invalid disk index.");
        return CU_ERR_INVALID;
    }
    char name[48];
    CuU64 sectors = 0;
    CuU32 sector_size = 0;
    CuU32 flags = 0;
    name[0] = '\0';
    if (g_api->disk_info(target, name, sizeof(name), &sectors, &sector_size,
                         &flags) != CU_OK ||
        (flags & 1) != 0 || (flags & 2) == 0) {
        print_line("Target must be a writable data disk.");
        return CU_ERR_INVALID;
    }
    if (volume_for_device(target) == 0) {
        print_line("Target is the live system volume; choose another disk.");
        return CU_ERR_STATE;
    }

    print("Type YES to format target as CuFS: ");
    if (!read_line(line, sizeof(line)) || !cu_text_equal(line, "YES")) {
        print_line("Cancelled.");
        return CU_ERR_STATE;
    }

    print_line("Formatting target...");
    CuI32 status = g_api->fs_format(target, 2);
    if (status != CU_OK) {
        print_line("Format failed.");
        return status;
    }
    // fs_format() mounts the new CuFS volume itself.

    const CuU32 volume = volume_for_device(target);
    char target_root[32];
    target_root[0] = '/';
    target_root[1] = 'd';
    target_root[2] = 'i';
    target_root[3] = 's';
    target_root[4] = 'k';
    target_root[5] = static_cast<char>('1' + volume);
    target_root[6] = '\0';

    print_line("Copying /disk1 -> target...");
    if (!copy_tree("/disk1", target_root, 0)) {
        print_line("Copy failed.");
        return CU_ERR_IO;
    }
    char system_path[PATH_BYTES];
    build_path(system_path, sizeof(system_path), target_root, "system");
    (void)g_api->fs_mkdir(system_path);
    char marker[PATH_BYTES];
    build_path(marker, sizeof(marker), target_root, "system/install.log");
    const char text[] = "CopperOS installed by CuInstaller\n";
    (void)g_api->fs_write(marker, text, text_length(text), 0);

    print_line("Install complete. Remove the installer media and reboot.");
    return CU_OK;
}

CuI32 installer_init(const CuKernelApi* api, CuModuleSelf* self)
{
    g_api = api;
    g_self = self;
    return CU_OK;
}

CuI32 installer_start(void)
{
    if (g_api == 0) {
        return CU_ERR_STATE;
    }
    if (g_api->log != 0) {
        g_api->log(CU_LOG_INFO, "CuInstaller: taking over");
    }
    (void)run_installer();
    return CU_OK;
}

void installer_stop(void)
{
}

void installer_deinit(void)
{
    g_api = 0;
    g_self = 0;
}

const char* const g_dependencies[] = {"cu.log", "cu.fs", "cu.disk"};

const CuModuleDescriptor g_descriptor = {
    sizeof(CuModuleDescriptor),
    CU_MODULE_ABI_MAJOR,
    CU_MODULE_ABI_MINOR,
    CU_MODULE_FLAG_PERSISTENT,
    "CuInstaller",
    "1.2.0",
    CU_CAP_LOG | CU_CAP_CONSOLE | CU_CAP_FS | CU_CAP_DRIVE,
    g_dependencies,
    3,
    installer_init,
    installer_start,
    installer_stop,
    installer_deinit,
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
