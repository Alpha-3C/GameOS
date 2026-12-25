#pragma once
#include <stdint.h>
typedef struct { uint64_t next; unsigned fraction; } FrameClock;
void pace_reset(FrameClock *);
void pace_wait(FrameClock *,unsigned fps);
