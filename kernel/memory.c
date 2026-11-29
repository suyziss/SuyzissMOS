#include "memory.h"

#define FDT_MAGIC 0xD00DFEEDu
#define FDT_BEGIN_NODE 1u
#define FDT_END_NODE 2u
#define FDT_PROP 3u
#define FDT_NOP 4u
#define FDT_END 9u
#define FDT_HEADER_SIZE 40u
#define MAX_PAGES 262144u
#define MAP_BYTES (MAX_PAGES / 8u)
#define MAX_DEPTH 16u
#define MAX_RESERVED 64u

extern uint8_t __kernel_start[];
extern uint8_t __kernel_end[];

uint64_t boot_dtb_ptr;
static uint8_t allocated[MAP_BYTES];
static uint8_t managed[MAP_BYTES];

typedef struct page_node { struct page_node *next; } page_node_t;
typedef struct memory_range { uint64_t base, size; } memory_range_t;

static page_node_t *free_list;
static memory_range_t reserved[MAX_RESERVED];
static uint32_t reserved_count;
static uint64_t ram_base, ram_size, total_pages, free_pages;

static uint32_t be32(const void *ptr)
{
    const uint8_t *p = ptr;
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static uint64_t be64(const void *ptr)
{
    const uint8_t *p = ptr;
    return ((uint64_t)be32(p) << 32) | be32(p + 4);
}

static uint64_t be_cells(const uint8_t *p, uint32_t cells)
{
    uint64_t value = 0;
    for (uint32_t i = 0; i < cells; ++i)
        value = (value << 32) | be32(p + i * 4u);
    return value;
}

static bool add_overflow_u64(uint64_t a, uint64_t b, uint64_t *out)
{
    *out = a + b;
    return *out < a;
}

static bool bounded_string_equal(const uint8_t *s, uint32_t length,
                                 const char *expected)
{
    uint32_t i = 0;
    while (i < length && expected[i] && s[i] == (uint8_t)expected[i]) ++i;
    return i < length && s[i] == 0 && expected[i] == 0;
}

static bool bounded_string_prefix(const uint8_t *s, uint32_t length,
                                  const char *prefix)
{
    uint32_t i = 0;
    while (prefix[i]) {
        if (i >= length || s[i] != (uint8_t)prefix[i]) return false;
        ++i;
    }
    return i == length || s[i] == '@' || s[i] == 0;
}

static bool getbit(const uint8_t *map, uint64_t n)
{
    return (map[n >> 3] & (uint8_t)(1u << (n & 7u))) != 0;
}

static void setbit(uint8_t *map, uint64_t n)
{
    map[n >> 3] |= (uint8_t)(1u << (n & 7u));
}

static void clrbit(uint8_t *map, uint64_t n)
{
    map[n >> 3] &= (uint8_t)~(1u << (n & 7u));
}

static bool add_reserved(uint64_t base, uint64_t size)
{
    uint64_t end;
    if (!size || add_overflow_u64(base, size, &end)) return false;
    if (reserved_count >= MAX_RESERVED) return false;
    reserved[reserved_count++] = (memory_range_t){ base, size };
    return true;
}

static bool parse_reg_ranges(const uint8_t *data, uint32_t length,
                             uint32_t ac, uint32_t sc,
                             uint64_t *base, uint64_t *size,
                             bool save_all)
{
    uint32_t tuple = (ac + sc) * 4u;
    if (!tuple || length < tuple || (length % tuple) != 0) return false;

    bool first = true;
    for (uint32_t offset = 0; offset < length; offset += tuple) {
        uint64_t address = be_cells(data + offset, ac);
        uint64_t bytes = be_cells(data + offset + ac * 4u, sc);
        uint64_t end;
        if (!bytes || add_overflow_u64(address, bytes, &end)) return false;
        if (first) {
            *base = address;
            *size = bytes;
            first = false;
        }
        if (save_all && !add_reserved(address, bytes)) return false;
    }
    return !first;
}

static bool parse_fdt(uint64_t address, uint64_t *base, uint64_t *size)
{
    if (!address || (address & 3u)) return false;
    const uint8_t *blob = (const uint8_t *)(uintptr_t)address;
    if (be32(blob) != FDT_MAGIC) return false;

    uint32_t total = be32(blob + 4);
    uint32_t struct_off = be32(blob + 8);
    uint32_t strings_off = be32(blob + 12);
    uint32_t reserve_off = be32(blob + 16);
    uint32_t version = be32(blob + 20);
    uint32_t strings_size = be32(blob + 32);
    uint32_t struct_size = be32(blob + 36);

    if (total < FDT_HEADER_SIZE || version < 16u || version > 17u ||
        struct_off > total || struct_size > total - struct_off ||
        strings_off > total || strings_size > total - strings_off ||
        reserve_off > total || reserve_off > struct_off)
        return false;

    const uint8_t *structure = blob + struct_off;
    const uint8_t *structure_end = structure + struct_size;
    const uint8_t *strings = blob + strings_off;
    const uint8_t *strings_end = strings + strings_size;

    reserved_count = 0;
    const uint8_t *rp = blob + reserve_off;
    bool reserve_terminated = false;
    while (rp + 16u <= structure) {
        uint64_t rbase = be64(rp);
        uint64_t rsize = be64(rp + 8);
        rp += 16u;
        if (!rbase && !rsize) {
            reserve_terminated = true;
            break;
        }
        if (!add_reserved(rbase, rsize)) return false;
    }
    if (!reserve_terminated) return false;

    uint32_t depth = 0;
    uint32_t address_cells[MAX_DEPTH] = { 2u };
    uint32_t size_cells[MAX_DEPTH] = { 1u };
    bool is_memory[MAX_DEPTH] = { false };
    bool is_reserved_parent[MAX_DEPTH] = { false };
    bool is_reserved_child[MAX_DEPTH] = { false };
    const uint8_t *reg_data[MAX_DEPTH] = { 0 };
    uint32_t reg_length[MAX_DEPTH] = { 0 };
    bool found_ram = false;

    const uint8_t *p = structure;
    while (p + 4u <= structure_end) {
        uint32_t token = be32(p);
        p += 4u;

        if (token == FDT_BEGIN_NODE) {
            if (depth >= MAX_DEPTH) return false;
            const uint8_t *name = p;
            const uint8_t *name_end = name;
            while (name_end < structure_end && *name_end) ++name_end;
            if (name_end == structure_end) return false;
            uint32_t name_len = (uint32_t)(name_end - name);
            address_cells[depth] = depth ? address_cells[depth - 1u] : 2u;
            size_cells[depth] = depth ? size_cells[depth - 1u] : 1u;
            is_memory[depth] = depth == 1u && bounded_string_prefix(name, name_len, "memory");
            is_reserved_parent[depth] = depth == 1u &&
                bounded_string_equal(name, name_len, "reserved-memory");
            is_reserved_child[depth] = depth == 2u && is_reserved_parent[depth - 1u];
            reg_data[depth] = 0;
            reg_length[depth] = 0;
            uintptr_t next = ((uintptr_t)(name_end + 1u) + 3u) & ~(uintptr_t)3u;
            if (next > (uintptr_t)structure_end) return false;
            p = (const uint8_t *)next;
            ++depth;
        } else if (token == FDT_END_NODE) {
            if (!depth) return false;
            --depth;
            if (is_memory[depth] && reg_data[depth] && !found_ram) {
                if (!parse_reg_ranges(reg_data[depth], reg_length[depth],
                                      address_cells[depth], size_cells[depth],
                                      base, size, false))
                    return false;
                found_ram = true;
            }
            if (is_reserved_child[depth] && reg_data[depth]) {
                uint64_t ignored_base = 0, ignored_size = 0;
                if (!parse_reg_ranges(reg_data[depth], reg_length[depth],
                                      address_cells[depth], size_cells[depth],
                                      &ignored_base, &ignored_size, true))
                    return false;
            }
        } else if (token == FDT_PROP) {
            if (depth == 0u || p + 8u > structure_end) return false;
            uint32_t length = be32(p);
            uint32_t nameoff = be32(p + 4);
            p += 8u;
            if (length > (uint32_t)(structure_end - p) || nameoff >= strings_size)
                return false;

            const uint8_t *prop_name = strings + nameoff;
            const uint8_t *prop_end = prop_name;
            while (prop_end < strings_end && *prop_end) ++prop_end;
            if (prop_end == strings_end) return false;
            uint32_t prop_name_len = (uint32_t)(prop_end - prop_name);

            if (bounded_string_equal(prop_name, prop_name_len, "#address-cells")) {
                if (length != 4u) return false;
                address_cells[depth - 1u] = be32(p);
            } else if (bounded_string_equal(prop_name, prop_name_len, "#size-cells")) {
                if (length != 4u) return false;
                size_cells[depth - 1u] = be32(p);
            } else if (bounded_string_equal(prop_name, prop_name_len, "device_type")) {
                if (bounded_string_equal(p, length, "memory"))
                    is_memory[depth - 1u] = true;
            } else if (bounded_string_equal(prop_name, prop_name_len, "reg")) {
                reg_data[depth - 1u] = p;
                reg_length[depth - 1u] = length;
            }

            if (address_cells[depth - 1u] < 1u || address_cells[depth - 1u] > 2u ||
                size_cells[depth - 1u] < 1u || size_cells[depth - 1u] > 2u)
                return false;
            uintptr_t next = ((uintptr_t)(p + length) + 3u) & ~(uintptr_t)3u;
            if (next > (uintptr_t)structure_end) return false;
            p = (const uint8_t *)next;
        } else if (token == FDT_NOP) {
            continue;
        } else if (token == FDT_END) {
            return found_ram && depth == 0u && *size != 0;
        } else {
            return false;
        }
    }
    return false;
}

static bool overlaps(uint64_t a, uint64_t al, uint64_t b, uint64_t bl)
{
    uint64_t ae, be;
    if (!al || !bl || add_overflow_u64(a, al, &ae) ||
        add_overflow_u64(b, bl, &be)) return true;
    return a < be && b < ae;
}

bool memory_init(uint64_t dtb)
{
    free_list = 0;
    free_pages = 0;
    total_pages = 0;
    ram_base = 0;
    ram_size = 0;
    reserved_count = 0;
    for (uint64_t i = 0; i < MAP_BYTES; ++i) {
        allocated[i] = 0xFF;
        managed[i] = 0;
    }

    if (!parse_fdt(dtb, &ram_base, &ram_size)) return false;

    uint64_t raw_end;
    if (add_overflow_u64(ram_base, ram_size, &raw_end)) return false;
    if (ram_base > UINT64_MAX - (PAGE_SIZE - 1u)) return false;
    uint64_t first = (ram_base + PAGE_SIZE - 1u) & ~(PAGE_SIZE - 1u);
    uint64_t end = raw_end & ~(PAGE_SIZE - 1u);
    if (end <= first) return false;

    uint64_t available_pages = (end - first) / PAGE_SIZE;
    if (available_pages > MAX_PAGES) {
        available_pages = MAX_PAGES;
        end = first + available_pages * PAGE_SIZE;
        ram_size = end - ram_base;
    }
    total_pages = available_pages;

    uint64_t kernel_start = (uint64_t)(uintptr_t)__kernel_start;
    uint64_t kernel_end = (uint64_t)(uintptr_t)__kernel_end;
    if (kernel_end < kernel_start || dtb > UINT64_MAX - 4u) return false;
    uint64_t dtb_total = be32((const void *)(uintptr_t)(dtb + 4u));
    uint64_t dtb_end;
    if (dtb_total < FDT_HEADER_SIZE || add_overflow_u64(dtb, dtb_total, &dtb_end) ||
        dtb_end > UINT64_MAX - (PAGE_SIZE - 1u)) return false;
    uint64_t dtb_start_page = dtb & ~(PAGE_SIZE - 1u);
    uint64_t dtb_end_page = (dtb_end + PAGE_SIZE - 1u) & ~(PAGE_SIZE - 1u);

    for (uint64_t index = 0; index < total_pages; ++index) {
        uint64_t address = first + index * PAGE_SIZE;
        bool reserved_page = overlaps(address, PAGE_SIZE,
                                      kernel_start, kernel_end - kernel_start) ||
                             overlaps(address, PAGE_SIZE,
                                      dtb_start_page, dtb_end_page - dtb_start_page);
        for (uint32_t r = 0; !reserved_page && r < reserved_count; ++r)
            reserved_page = overlaps(address, PAGE_SIZE,
                                      reserved[r].base, reserved[r].size);

        if (!reserved_page) {
            clrbit(allocated, index);
            setbit(managed, index);
            page_node_t *node = (page_node_t *)(uintptr_t)address;
            node->next = free_list;
            free_list = node;
            ++free_pages;
        }
    }
    return free_pages != 0;
}

void *page_alloc(void)
{
    if (!free_list) return 0;
    page_node_t *node = free_list;
    if (ram_base > UINT64_MAX - (PAGE_SIZE - 1u)) return 0;
    uint64_t first = (ram_base + PAGE_SIZE - 1u) & ~(PAGE_SIZE - 1u);
    uint64_t address = (uint64_t)(uintptr_t)node;
    if (address < first || (address & (PAGE_SIZE - 1u))) return 0;

    uint64_t index = (address - first) / PAGE_SIZE;
    if (index >= total_pages || !getbit(managed, index) || getbit(allocated, index))
        return 0;

    free_list = node->next;
    setbit(allocated, index);
    --free_pages;
    return node;
}

bool page_free(void *ptr)
{
    if (!ptr) return false;
    uint64_t address = (uint64_t)(uintptr_t)ptr;
    if (ram_base > UINT64_MAX - (PAGE_SIZE - 1u)) return false;
    uint64_t first = (ram_base + PAGE_SIZE - 1u) & ~(PAGE_SIZE - 1u);
    if ((address & (PAGE_SIZE - 1u)) || address < first) return false;

    uint64_t index = (address - first) / PAGE_SIZE;
    if (index >= total_pages || !getbit(managed, index) || !getbit(allocated, index))
        return false;

    clrbit(allocated, index);
    page_node_t *node = (page_node_t *)ptr;
    node->next = free_list;
    free_list = node;
    ++free_pages;
    return true;
}

uint64_t memory_total_pages(void) { return total_pages; }
uint64_t memory_free_pages(void) { return free_pages; }
uint64_t memory_ram_base(void) { return ram_base; }
uint64_t memory_ram_size(void) { return ram_size; }
