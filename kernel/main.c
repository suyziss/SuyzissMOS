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
    } else {
        uart_puts("[memory] FDT parse or allocator initialization failed\r\n");
    }

    uart_puts("[boot] milestone 0.4 memory manager initialized\r\n");
    console_run();
}
