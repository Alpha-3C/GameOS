#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct { const uint8_t *data; unsigned size; } File;
extern const uint8_t pack_start[], pack_end[];
bool mount_pack(const void *, unsigned);
File lookup(const char *);
bool read_at(File, unsigned offset, void *, unsigned count);
uint32_t digest(const void *, unsigned);
