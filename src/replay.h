#pragma once
#include <stdbool.h>
#include <stdint.h>
#define MAX_FRAMES 18000
#define STRIDE 60
#define MAX_CHANGES 2048
typedef struct { unsigned frame,keys; } Change;
typedef struct {
    unsigned rom,frames,count;
    Change events[MAX_CHANGES];
} Tape;
bool valid_tape(const Tape *,unsigned bytes,unsigned rom);
bool replay_active(void);
void replay_init(unsigned rom);
bool replay_key(unsigned key);
unsigned replay_input(unsigned live);
void replay_end_frame(const uint32_t *pixels);
