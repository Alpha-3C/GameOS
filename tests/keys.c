#include "board.h"
#include "input.h"
#include "draw.h"
#include "thread.h"

void probe(void) {
    display_init();
    input_init();
    rect(0,0,480,320,0x29170e);
    label(24,24,"GAMEOS",4,0xc3ed55);
    label(24,66,"KEY TEST",2,0xffffff);
    rect(24,100,432,2,0x705340);
    label(24,272,"MOVE WITH ARROWS",2,0xffc894);
    int x = 228, y = 168;
    rect(x,y,24,24,0xc3ed55);
    log_line("KEYS: ready");
    for (;;) {
        unsigned k = input_poll();
        struct event ev;
        while (input_next(&ev)) log_number(ev.down ? "down=" : "up=", ev.key);
        int nx = x + 4 * (!!(k & RIGHT) - !!(k & LEFT));
        int ny = y + 4 * (!!(k & DOWN) - !!(k & UP));
        if (nx < 24 || nx > 432) nx = x;
        if (ny < 112 || ny > 232) ny = y;
        if (nx != x || ny != y) {
            rect(x,y,24,24,0x29170e);
            x = nx; y = ny;
            rect(x,y,24,24,0xc3ed55);
        }
        sleep_ms(16);
    }
}
