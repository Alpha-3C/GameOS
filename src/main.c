#include "board.h"
#include "memory.h"
#include "irq.h"

static volatile unsigned boot_count;

static void uart_put(char ch) {
    while (REG32(UART0 + 0x18) & (1u << 5)) {}
    REG32(UART0) = ch;
}

static void uart_write(const char *s) {
    while (*s) uart_put(*s++);
}

void log_line(const char *message) {
    uart_write(message);
    uart_put('\n');
}

void log_number(const char *key, unsigned value) {
    char digits[10];
    int used = 0;
    do {
        digits[used++] = '0' + value % 10;
        value /= 10;
    } while (value);
    uart_write(key);
    while (used) uart_put(digits[--used]);
    uart_put('\n');
}

void panic(unsigned vector, unsigned pc, unsigned status) {
    // 异常栈上只用串口输出，避免故障处理依赖堆或调度器。
    log_number("PANIC vector=", vector);
    log_number("pc=", pc);
    log_number("cpsr=", status);
    log_line("PANIC: halted");
    for (;;) __asm__ volatile("wfi");
}

void kernel_main(void) {
    REG32(UART0 + 0x30) = 0x101;  // UARTEN and TXE
    log_line("BOOT: kernel_main");
    if (boot_count++ != 0) {
        log_line("FAIL: BSS");
        return;
    }
    log_line("BOOT: BSS zero");
    if (!memory_init()) {
        log_line("FAIL: kernel heap");
        return;
    }
    irq_init();
    probe();
}
