#include <stdint.h>
#include <stdbool.h>
#include "memory.h"

void uart_puts(const char *text);
void uart_puthex(uint64_t value);
char uart_getc(void);

static void clear_screen(void) { uart_puts("\x1b[2J\x1b[H"); }

static void memory_info(void)
{
    uart_puts("\r\n  RAM base:       "); uart_puthex(memory_ram_base());
    uart_puts("\r\n  RAM size:       "); uart_puthex(memory_ram_size());
    uart_puts("\r\n  Total pages:    "); uart_puthex(memory_total_pages());
    uart_puts("\r\n  Free pages:     "); uart_puthex(memory_free_pages());
    uart_puts("\r\n  Page size:      4 KiB\r\n");
}

static void allocator_test(void)
{
    uint64_t before = memory_free_pages();
    void *a = page_alloc(), *b = page_alloc();
    uart_puts("\r\n  Allocate A: "); uart_puts(a ? "OK " : "FAILED ");
    if (a) uart_puthex((uint64_t)(uintptr_t)a);
    uart_puts("\r\n  Allocate B: "); uart_puts(b ? "OK " : "FAILED ");
    if (b) uart_puthex((uint64_t)(uintptr_t)b);
    bool fa = a && page_free(a), fb = b && page_free(b);
    bool double_free_rejected = a && !page_free(a);
    bool null_free_rejected = !page_free(0);
    uart_puts("\r\n  Free both: "); uart_puts(fa && fb ? "OK" : "FAILED");
    uart_puts("\r\n  Double free rejected: ");
    uart_puts(double_free_rejected ? "YES" : "NO");
    uart_puts("\r\n  NULL free rejected: ");
    uart_puts(null_free_rejected ? "YES" : "NO");
    uart_puts("\r\n  Counter restored: ");
    uart_puts(memory_free_pages() == before ? "YES\r\n" : "NO\r\n");
}

static void draw(void)
{
    clear_screen();
    uart_puts("\x1b[1;35m");
    uart_puts("  +----------------------------------------------------------+\r\n");
    uart_puts("  |                       SUYZISSOS                           |\r\n");
    uart_puts("  +----------------------------------------------------------+\r\n");
    uart_puts("\x1b[0m");
    uart_puts("  ARM64  /  QEMU VIRT  /  DEVELOPMENT BUILD 0.4\r\n");
    uart_puts("  ------------------------------------------------------------\r\n");
    uart_puts("  SYSTEM STATUS\r\n");
    uart_puts("    Kernel:       RUNNING\r\n");
    uart_puts("    Memory:       ");
    uart_puts(memory_total_pages() ? "ONLINE\r\n" : "UNAVAILABLE\r\n");
    uart_puts("    Page size:    4 KiB\r\n");
    uart_puts("  ------------------------------------------------------------\r\n");
    uart_puts("  MENU\r\n");
    uart_puts("    [1] Memory information\r\n");
    uart_puts("    [2] Page allocator test\r\n");
    uart_puts("    [R] Redraw interface\r\n");
    uart_puts("    [Q] Halt kernel\r\n");
    uart_puts("  ------------------------------------------------------------\r\n");
    uart_puts("  Select an option: ");
}

void console_run(void)
{
    draw();
    uart_puts("\r\n[ui] SuyzissOS Console 0.4 ready\r\n");
    for (;;) {
        char key = uart_getc();
        if (key == '1') {
            memory_info();
            uart_puts("\r\nPress any key to return...");
            (void)uart_getc(); draw();
        } else if (key == '2') {
            allocator_test();
            uart_puts("\r\nPress any key to return...");
            (void)uart_getc(); draw();
        } else if (key == 'r' || key == 'R') {
            draw();
        } else if (key == 'q' || key == 'Q') {
            uart_puts("\r\nSuyzissOS halted.\r\n");
            for (;;) __asm__ volatile("wfe");
        }
    }
}
