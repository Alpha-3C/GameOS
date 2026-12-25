#include "board.h"
#include "input.h"
#include "music.h"
#include "thread.h"
#include "draw.h"
void probe(void) {
    display_init();
    input_init();
    if (!music_start() || music_start()) { log_line("FAIL: player"); return; }
    log_line("MUSIC: ready");
    unsigned loops = 0;
    for (;;) {
        input_poll();
        struct event e;
        while (input_next(&e)) {
            if (e.key == MUSIC && e.down) {
                music_toggle();
                log_number("pause=", music_paused());
            }
        }
        if (music_loops() != loops) log_number("loops=", ++loops);
        rect(24,100,440,120,0x29170e);
        label(48,126,music_paused() ? "PAUSED" : "PLAYING",5,0xc3ed55);
        label(48,182,"M TO TOGGLE",2,0xffffff);
        sleep_ms(16);
    }
}
