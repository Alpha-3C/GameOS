#pragma once
#include <stdint.h>
#include <stdbool.h>

#define TIMER_IRQ 34u
#define TIMER0 0x10011000u

static inline unsigned irq_save(void) {
    unsigned flags;
    __asm__ volatile("mrs %0, cpsr\n cpsid i" : "=r"(flags) :: "memory");
    return flags;
}

static inline void irq_restore(unsigned flags) {
    if (!(flags & 0x80)) __asm__ volatile("cpsie i" ::: "memory");
}

void irq_init(void);
bool irq_register(unsigned id, void (*handler)(void));
uint64_t uptime_ms(void);
