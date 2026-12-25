#include "pace.h"
#include "irq.h"
#include "thread.h"

void pace_reset(FrameClock *clock) {
    clock->next=uptime_ms();
    clock->fraction=0;
}
void pace_wait(FrameClock *clock,unsigned fps) {
    if(!fps || fps>120) return;
    // 余数累加，60 Hz 的帧预算按 16、17、17 tick 循环。
    clock->fraction+=1000;
    clock->next+=clock->fraction/fps;
    clock->fraction%=fps;
    uint64_t now=uptime_ms();
    if(clock->next>now) sleep_ms(clock->next-now);
    else if(now-clock->next>=1000/fps) {
        // 落后一帧以上，丢弃积压的等待债务，不跳过模拟帧。
        clock->next=now;
        clock->fraction=0;
    }
}
