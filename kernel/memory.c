#include "memory.h"

#define FDT_MAGIC 0xD00DFEEDu
#define FDT_BEGIN_NODE 1u
#define FDT_END_NODE 2u
#define FDT_PROP 3u
#define FDT_NOP 4u
#define FDT_END 9u
#define MAX_PAGES 262144u
#define MAP_BYTES (MAX_PAGES / 8u)
#define MAX_DEPTH 16u

extern uint8_t __kernel_start[];
extern uint8_t __kernel_end[];

uint64_t boot_dtb_ptr;
static uint8_t allocated[MAP_BYTES];
static uint8_t managed[MAP_BYTES];

typedef struct page_node { struct page_node *next; } page_node_t;
static page_node_t *free_list;
static uint64_t ram_base, ram_size, total_pages, free_pages;

static uint32_t be32(const void *ptr)
{
    const uint8_t *p = ptr;
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static uint64_t be_cells(const uint8_t *p, uint32_t cells)
{
    uint64_t v = 0;
    for (uint32_t i = 0; i < cells; ++i) v = (v << 32) | be32(p + i * 4u);
    return v;
}

static bool eq(const char *a, const char *b)
{
    while (*a && *b && *a == *b) { ++a; ++b; }
    return *a == 0 && *b == 0;
}

static bool getbit(const uint8_t *map, uint64_t n)
{
    return (map[n >> 3] & (uint8_t)(1u << (n & 7u))) != 0;
}
static void setbit(uint8_t *map, uint64_t n) { map[n >> 3] |= (uint8_t)(1u << (n & 7u)); }
static void clrbit(uint8_t *map, uint64_t n) { map[n >> 3] &= (uint8_t)~(1u << (n & 7u)); }

static bool parse_ram(uint64_t address, uint64_t *base, uint64_t *size)
{
    const uint8_t *blob = (const uint8_t *)(uintptr_t)address;
    if (!blob || be32(blob) != FDT_MAGIC) return false;
    uint32_t total = be32(blob + 4), so = be32(blob + 8), no = be32(blob + 12);
    if (total < 40 || so >= total || no >= total) return false;

    const uint8_t *p = blob + so, *limit = blob + total, *strings = blob + no;
    uint32_t ac = 2, sc = 1, depth = 0;
    bool is_mem[MAX_DEPTH] = { false };
    const uint8_t *reg[MAX_DEPTH] = { 0 };
    uint32_t reg_len[MAX_DEPTH] = { 0 };

    while (p + 4 <= limit) {
        uint32_t token = be32(p); p += 4;
        if (token == FDT_BEGIN_NODE) {
            if (depth >= MAX_DEPTH || p >= limit) return false;
            const char *name = (const char *)p;
            const uint8_t *end = p;
            while (end < limit && *end) ++end;
            if (end == limit) return false;
            is_mem[depth] = depth > 0 && name[0]=='m' && name[1]=='e' &&
                            name[2]=='m' && name[3]=='o' && name[4]=='r' &&
                            name[5]=='y';
            reg[depth] = 0; reg_len[depth] = 0;
            p = (const uint8_t *)(((uintptr_t)(end + 1) + 3u) & ~(uintptr_t)3u);
            ++depth;
        } else if (token == FDT_END_NODE) {
            if (!depth) return false;
            --depth;
            if (is_mem[depth] && reg[depth] && ac >= 1 && ac <= 2 && sc >= 1 && sc <= 2) {
                uint32_t need = (ac + sc) * 4u;
                if (reg_len[depth] >= need) {
                    *base = be_cells(reg[depth], ac);
                    *size = be_cells(reg[depth] + ac * 4u, sc);
                    return *size != 0;
                }
            }
        } else if (token == FDT_PROP) {
            if (p + 8 > limit || !depth) return false;
            uint32_t len = be32(p), nameoff = be32(p + 4); p += 8;
            if (p + len > limit || strings + nameoff >= limit) return false;
            const char *name = (const char *)(strings + nameoff);
            if (depth == 1 && eq(name, "#address-cells") && len >= 4) ac = be32(p);
            else if (depth == 1 && eq(name, "#size-cells") && len >= 4) sc = be32(p);
            else if (eq(name, "device_type") && len >= 7 && eq((const char *)p, "memory"))
                is_mem[depth - 1] = true;
            else if (eq(name, "reg")) { reg[depth - 1] = p; reg_len[depth - 1] = len; }
            p = (const uint8_t *)(((uintptr_t)(p + len) + 3u) & ~(uintptr_t)3u);
        } else if (token == FDT_NOP) {
            continue;
        } else if (token == FDT_END) {
            break;
        } else return false;
    }
    return false;
}

static bool overlap(uint64_t a, uint64_t al, uint64_t b, uint64_t bl)
{
    return al && bl && a < b + bl && b < a + al;
}

bool memory_init(uint64_t dtb)
{
    free_list = 0; free_pages = 0; total_pages = 0; ram_base = 0; ram_size = 0;
    for (uint64_t i = 0; i < MAP_BYTES; ++i) { allocated[i] = 0xFF; managed[i] = 0; }
    if (!parse_ram(dtb, &ram_base, &ram_size)) return false;

    uint64_t first = (ram_base + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    uint64_t end = (ram_base + ram_size) & ~(PAGE_SIZE - 1);
    if (end <= first || end - first > (uint64_t)MAX_PAGES * PAGE_SIZE) return false;

    uint64_t ks = (uint64_t)(uintptr_t)__kernel_start;
    uint64_t ke = (uint64_t)(uintptr_t)__kernel_end;
    uint64_t dtb_len = be32((const void *)(uintptr_t)(dtb + 4));
    uint64_t ds = dtb & ~(PAGE_SIZE - 1);
    uint64_t de = (dtb + dtb_len + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    total_pages = (end - first) / PAGE_SIZE;

    for (uint64_t addr = first; addr < end; addr += PAGE_SIZE) {
        uint64_t index = (addr - first) / PAGE_SIZE;
        bool reserved = overlap(addr, PAGE_SIZE, ks, ke - ks) ||
                        overlap(addr, PAGE_SIZE, ds, de - ds);
        if (!reserved) {
            clrbit(allocated, index); setbit(managed, index);
            page_node_t *node = (page_node_t *)(uintptr_t)addr;
            node->next = free_list; free_list = node; ++free_pages;
        }
    }
    return free_pages != 0;
}

void *page_alloc(void)
{
    if (!free_list) return 0;
    page_node_t *node = free_list;
    uint64_t first = (ram_base + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    uint64_t addr = (uint64_t)(uintptr_t)node;
    if (addr < first || (addr & (PAGE_SIZE - 1))) return 0;
    uint64_t index = (addr - first) / PAGE_SIZE;
    if (index >= total_pages || !getbit(managed, index) || getbit(allocated, index)) return 0;
    free_list = node->next;
    setbit(allocated, index); --free_pages;
    return node;
}

bool page_free(void *ptr)
{
    uint64_t addr = (uint64_t)(uintptr_t)ptr;
    uint64_t first = (ram_base + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    if ((addr & (PAGE_SIZE - 1)) || addr < first) return false;
    uint64_t index = (addr - first) / PAGE_SIZE;
    if (index >= total_pages || !getbit(managed, index) || !getbit(allocated, index)) return false;
    clrbit(allocated, index);
    page_node_t *node = ptr; node->next = free_list; free_list = node; ++free_pages;
    return true;
}

uint64_t memory_total_pages(void) { return total_pages; }
uint64_t memory_free_pages(void) { return free_pages; }
uint64_t memory_ram_base(void) { return ram_base; }
uint64_t memory_ram_size(void) { return ram_size; }
