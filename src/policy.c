#include "policy.h"
#include "board.h"
#include "thread.h"
#include "input.h"
#include "irq.h"

volatile unsigned policy, water, underruns, max_delay;
volatile bool pressure;
static unsigned hist[1024], samples, baseline;
void stress(void) {
    for (;;) {
        while (pressure) __asm__ volatile("nop");
        sleep_ms(10);
    }
}
void sample_frame(unsigned dt) {
    ++hist[dt < 1024 ? dt : 1023];
    ++samples;
}
void metrics_reset(void) {
    for(unsigned i=0;i<1024;i++) hist[i]=0;
    samples=max_delay=0;
    baseline=underruns;
}
void metrics_report(void) {
    unsigned i=0,n=0;
    for(;i<1024;i++) if((n+=hist[i])*100>=99*samples) break;
    log_number("mode=",policy);
    log_number("samples=",samples);
    log_number("p99=",i);
    log_number("empty=",underruns-baseline);
    log_number("delay=",max_delay);
}
void policy_key(unsigned key) {
    if(key!=MODE && key!=LOAD) return;
    metrics_report();
    if(key==MODE) policy=(policy+1)%3;
    else pressure=!pressure;
    metrics_reset();
    log_number("policy=",policy);
    log_number("pressure=",pressure);
}
