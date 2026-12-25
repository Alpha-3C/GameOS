#pragma once
#include <stdint.h>
#include <stdbool.h>
#define WORKERS 4
bool thread_create(void (*entry)(void));
void sleep_ms(unsigned ms);
uint32_t *schedule(uint32_t *sp);
