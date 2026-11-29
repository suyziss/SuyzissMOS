#include <stdint.h>

#define UART0_BASE 0x09000000UL
#define UARTDR     (*(volatile uint32_t *)(UART0_BASE + 0x000))
#define UARTFR     (*(volatile uint32_t *)(UART0_BASE + 0x018))
#define UARTIBRD   (*(volatile uint32_t *)(UART0_BASE + 0x024))
#define UARTFBRD   (*(volatile uint32_t *)(UART0_BASE + 0x028))
#define UARTLCR_H  (*(volatile uint32_t *)(UART0_BASE + 0x02C))
#define UARTCR     (*(volatile uint32_t *)(UART0_BASE + 0x030))
#define UARTIMSC   (*(volatile uint32_t *)(UART0_BASE + 0x038))
#define UARTICR    (*(volatile uint32_t *)(UART0_BASE + 0x044))
#define UARTFR_RXFE (1u << 4)
#define UARTFR_TXFF (1u << 5)

void uart_init(void)
{
    UARTCR = 0; UARTIMSC = 0; UARTICR = 0x7FF;
    UARTIBRD = 13; UARTFBRD = 1;
    UARTLCR_H = (3u << 5) | (1u << 4);
    UARTCR = (1u << 0) | (1u << 8) | (1u << 9);
}

static void uart_putc(char c)
{
    while (UARTFR & UARTFR_TXFF) __asm__ volatile("nop");
    UARTDR = (uint32_t)c;
}

void uart_puts(const char *text)
{
    while (*text) {
        if (*text == '\n') uart_putc('\r');
        uart_putc(*text++);
    }
}

void uart_puthex(uint64_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    uart_puts("0x");
    for (int shift = 60; shift >= 0; shift -= 4)
        uart_putc(digits[(value >> shift) & 0x0F]);
}

char uart_getc(void)
{
    while (UARTFR & UARTFR_RXFE) __asm__ volatile("nop");
    return (char)(UARTDR & 0xFFu);
}
