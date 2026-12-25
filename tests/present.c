#include "board.h"
#include "irq.h"
#include "thread.h"
#include "draw.h"

static uint32_t pixels[240*160];
void probe(void) {
    display_init();
    for(unsigned i=0;i<240*160;i++) pixels[i]=0x3c9fe8;
    REG32(TIMER0+0x20)=~0u;
    REG32(TIMER0+0x28)=0x82;
    for(unsigned i=0;i<120;i++) {
        display_gba(pixels);
        display_present();
    }
    log_number("render_us=",~REG32(TIMER0+0x24));
    REG32(TIMER0+0x28)=0;
#ifdef DOUBLE_BUFFER
    const char *title="DOUBLE BUFFER";
    if(REG32(LCD+0x10)==0) { log_line("FAIL: base"); return; }
#else
    const char *title="SINGLE BUFFER";
#endif
    for(unsigned i=0;;i++) {
        unsigned c=(i&1)?0x3c9fe8:0xc67632;
        unsigned front=REG32(LCD+0x10);
        rect(0,0,480,160,c);
        label(24,24,title,4,0x241810);
        sleep_ms(40); // 模拟中途被抢占
        if(REG32(LCD+0x10)!=front) { log_line("FAIL: early swap"); return; }
        rect(0,160,480,160,c);
        label(24,225,"SAME FRAME",3,0x241810);
        display_present();
#ifdef DOUBLE_BUFFER
        if(REG32(LCD+0x10)==front) { log_line("FAIL: missing swap"); return; }
#endif
        if(i==0) log_line("PRESENT ready");
        sleep_ms(40);
    }
}
