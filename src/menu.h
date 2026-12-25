#pragma once
#include <stdbool.h>
#include <stdint.h>
bool menu_open(void);
unsigned menu_key(unsigned key);
void menu_draw(const uint32_t *pixels);
