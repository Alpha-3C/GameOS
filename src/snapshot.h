#pragma once
#include <stdbool.h>
#include <stdint.h>
struct mCore;
bool snapshots_init(struct mCore *,uint32_t *,unsigned);
bool snapshot_key(unsigned key);
void snapshot_frame(void);
void history_clear(void);
bool rewind_step(bool held);
const char *snapshot_notice(void);
