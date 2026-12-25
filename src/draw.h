#pragma once
#include <stdint.h>
void dim_game(const uint32_t *pixels);
void rect(int x, int y, int w, int h, uint32_t color);
void label(int x, int y, const char *s, int scale, uint32_t color);
