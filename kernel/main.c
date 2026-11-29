#include <stdint.h>

void uart_init(void);
void uart_puts(const char *text);

static void log_info(const char *message)
{
    uart_puts("[info] ");
    uart_puts(message);
    uart_puts("\r\n");
}

void kernel_main(void)
{
    uart_init();

    uart_puts("\r\n");
    uart_puts("SuyzissOS 0.2-dev\r\n");
    log_info("ARM64 entry reached");
    log_info("stack and BSS initialized");
    log_info("PL011 UART initialized");
    log_info("exception vector table installed");
    log_info("EL1/EL2/EL3 exception diagnostics ready");
    log_info("kernel is running in polling mode");
    uart_puts("[boot] milestone 0.3 complete\r\n");

    for (;;) {
        __asm__ volatile("wfe");
    }
}
