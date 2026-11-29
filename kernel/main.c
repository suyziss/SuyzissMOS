void uart_init(void);
void uart_puts(const char *text);

void kernel_main(void)
{
    uart_init();

    uart_puts("\r\n");
    uart_puts("SuyzissOS 0.1\r\n");
    uart_puts("[boot] ARM64 entry reached\r\n");
    uart_puts("[boot] stack and BSS ready\r\n");
    uart_puts("[hal] PL011 UART initialized\r\n");
    uart_puts("[kernel] hello from SuyzissOS\r\n");
    uart_puts("[boot] milestone 0.1 complete\r\n");

    for (;;) {
        __asm__ volatile("wfe");
    }
}
