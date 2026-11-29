#include <stdint.h>

void uart_init(void);
void uart_puts(const char *text);
void uart_puthex(uint64_t value);

__attribute__((noreturn))
void exception_panic(uint64_t vector,
                     uint64_t current_el,
                     uint64_t esr,
                     uint64_t elr,
                     uint64_t far,
                     uint64_t spsr)
{
    uart_init();

    uart_puts("\r\n");
    uart_puts("================================\r\n");
    uart_puts(" SUYZISSOS KERNEL EXCEPTION\r\n");
    uart_puts("================================\r\n");

    uart_puts("Vector:     ");
    uart_puthex(vector);
    uart_puts("\r\nCurrentEL: ");
    uart_puthex(current_el);
    uart_puts("\r\nESR:        ");
    uart_puthex(esr);
    uart_puts("\r\nELR:        ");
    uart_puthex(elr);
    uart_puts("\r\nFAR:        ");
    uart_puthex(far);
    uart_puts("\r\nSPSR:       ");
    uart_puthex(spsr);
    uart_puts("\r\nSystem halted.\r\n");

    for (;;) {
        __asm__ volatile("wfe");
    }
}
