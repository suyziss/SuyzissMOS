#include <stdint.h>
#include "memory.h"
#include "console.h"

void uart_init(void);
void uart_puts(const char *text);

void kernel_main(void)
{
    uart_init();
    uart_puts("\r\nSuyzissOS 0.4-dev\r\n");
    uart_puts("[boot] ARM64 entry reached\r\n");
    uart_puts("[boot] stack and BSS initialized\r\n");
    uart_puts("[boot] PL011 UART initialized\r\n");
    uart_puts("[boot] exception vector table installed\r\n");

    if (memory_init(boot_dtb_ptr)) {
        uart_puts("[memory] FDT parsed; physical page allocator online\r\n");
        uint64_t before = memory_free_pages();
        void *a = page_alloc();
        void *b = page_alloc();
        bool ok = a != 0 && b != 0;
        if (a) ok = page_free(a) && ok;
        if (b) ok = page_free(b) && ok;
        bool invalid_free_ok = a && !page_free(a) && !page_free(0);
        ok = (memory_free_pages() == before) && ok;
        uart_puts(ok ? "[test] page allocator allocate/free PASS\r\n"
                     : "[test] page allocator allocate/free FAIL\r\n");
        uart_puts(invalid_free_ok ? "[test] invalid frees rejected PASS\r\n"
                                  : "[test] invalid frees rejected FAIL\r\n");
    } else {
        uart_puts("[memory] FDT parse or allocator initialization failed\r\n");
        uart_puts("[test] page allocator SKIPPED\r\n");
    }

    uart_puts("[boot] milestone 0.4 memory manager initialized\r\n");
    console_run();
}
