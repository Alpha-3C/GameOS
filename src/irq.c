#include "profile.h"
#include "board.h"
#include "irq.h"

#define CPU 0x1e000100u
#define DIST 0x1e001000u
#define REG8(a) (*(volatile uint8_t *)(a))
#define LINES 96u

static void (*handlers[LINES])(void);
static volatile uint64_t ticks;

uint64_t uptime_ms(void) {
    // 32 位 CPU 读取 64 位计数时，避免中断恰好改写高低两半。
    unsigned flags = irq_save();
    uint64_t now = ticks;
    irq_restore(flags);
    return now;
}

// 仅注册共享外设中断，目标固定为 CPU 0。
bool irq_register(unsigned id, void (*handler)(void)) {
    if (id < 32 || id >= LINES || !handler) return false;
    unsigned flags = irq_save();
    bool available = !handlers[id];
    if (available) {
        handlers[id] = handler;
        REG8(DIST + 0x400 + id) = 0x80;
        REG8(DIST + 0x800 + id) = 1;
        REG32(DIST + 0x100 + 4 * (id / 32)) = 1u << (id % 32);
        __asm__ volatile("dsb sy" ::: "memory");
    }
    irq_restore(flags);
    return available;
}

void irq_dispatch(void) {
    // 读 IAR 确认中断，驱动先清设备，最后把原始应答值写回 EOIR。
    unsigned ack = REG32(CPU + 0x0c);
    unsigned id = ack & 1023;
    if (id >= 1020) return;
    if (id < LINES && handlers[id]) handlers[id]();
    else REG32(DIST + 0x180 + 4 * (id / 32)) = 1u << (id % 32);
    __asm__ volatile("dsb sy" ::: "memory");
    REG32(CPU + 0x10) = ack;
}

static void timer_tick(void) {
    REG32(TIMER0 + 12) = 1;
    ++ticks;
    trace_event(IRQ_EVENT,0);
}

void irq_init(void) {
    REG32(DIST) = 0;
    REG32(CPU + 4) = 0xff;
    REG32(CPU) = 1;
    REG32(TIMER0 + 8) = 0;
    REG32(TIMER0 + 12) = 1;
    irq_register(TIMER_IRQ, timer_tick);
    REG32(DIST) = 1;
    REG32(TIMER0) = 1000;  // SP804, 1 MHz
    REG32(TIMER0 + 8) = 0xe2;  // enabled, periodic, IRQ, 32-bit
    __asm__ volatile("dsb sy\n cpsie i" ::: "memory");
}
