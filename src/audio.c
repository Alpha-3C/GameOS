#include "board.h"

extern const uint16_t pcm_start[], pcm_end[];

void probe(void) {
    const unsigned tx_enable = 1, stereo_slots = (1 << 3) | (1 << 4);
    const unsigned compact = 1 << 15, fifo_enable = 1 << 16;
    REG32(AACI + 0x78) = 1;
    REG32(AACI + 4) = tx_enable | stereo_slots | compact | fifo_enable;
    log_line("AUDIO: PCM start");
    for (int repeat = 0; repeat < 2; ++repeat) {
        for (const uint16_t *p = pcm_start; p < pcm_end; ++p) {
            uint32_t sample = *p;
            // QEMU compact mode may drop a pair before TXFF. Wait for half-empty.
            while (!(REG32(AACI + 8) & (1u << 3))) {}
            REG32(AACI + 0x90) = sample | (sample << 16);
        }
    }
    log_line("AUDIO: submitted");
}
