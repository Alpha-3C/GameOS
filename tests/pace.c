#include "pace.h"
#include "irq.h"
#include "board.h"
#include "profile.h"
#include "thread.h"
#include "draw.h"

static void trial(bool busy) {
    FrameClock clock;
    pace_reset(&clock);
    uint64_t t=clock.next, prev=t;
    static volatile unsigned hist[101];
    for(unsigned i=0;i<=100;i++) hist[i]=0;
    unsigned base=idle_ticks();
    rect(0,0,480,320,0x29170e);
    label(30,65,busy?"BUSY WAIT":"TIMED SLEEP",5,0xc3ed55);
    label(30,136,"IDLE CPU",2,0xffffff);
    for(unsigned i=1;i<=120;i++) {
        if(busy) {
            while(uptime_ms()<t+i*1000/60) {}
        } else pace_wait(&clock,60);
        uint64_t now=uptime_ms();
        unsigned dt=now-prev;
        prev=now;
        ++hist[dt<100?dt:100];
        rect(30,170,(idle_ticks()-base)/5,24,0xffc894);
        rect(30,230,i*3,6,0xc3ed55);
    }
    unsigned n=0,p=0;
    while(p<100 && (n+=hist[p])<119) ++p;
    unsigned idle=idle_ticks()-base;
    log_number("idle=",idle);
    log_number("p99_interval=",p);
    if((busy && idle>5) || (!busy && idle<1500) || p<15 || p>35)
        log_line("FAIL: pacing");
}
void probe(void) {
    display_init();
    log_line("PACE start");
    trial(true);
    trial(false);
    FrameClock c;
    pace_reset(&c);
    uint64_t start=c.next;
    pace_wait(&c,0);
    pace_wait(&c,121);
    if(c.next!=start) { log_line("FAIL: invalid fps"); return; }
    // 90 tick 停顿后对比原算法连续无需等待的截止点数量。
    sleep_ms(90);
    unsigned late=uptime_ms()-start;
    log_number("old_overdue=",late*60/1000);
    pace_wait(&c,60);
    uint64_t t=uptime_ms();
    pace_wait(&c,60);
    unsigned dt=uptime_ms()-t;
    log_number("next_interval=",dt);
    if(dt<14 || dt>30) { log_line("FAIL: burst"); return; }
    log_line("PACE done");
}
