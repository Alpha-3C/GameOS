#pragma once
#include <stdint.h>

#define REG32(addr) (*(volatile uint32_t *)(addr))
#define UART0 0x10009000u
#define LCD   0x10020000u
#define AACI  0x10004000u

void log_line(const char *message);
void log_number(const char *key, unsigned value);
void probe(void);
void display_init(void);
void display_present(void);
void display_gba(const uint32_t *pixels);
