#include "profile.h"
#include "thread.h"
#include "irq.h"
#include "board.h"
#include "draw.h"
#include "memory.h"
#include "policy.h"
#include "input.h"
#define N 512
#define SLOTS (WORKERS+2)
static unsigned events[N], total, cpu[SLOTS], switches, ticks;
static volatile bool tracing;
static bool visible;

// 高 24 位 tick，低八位存事件类型和线程号。
void trace_event(enum kind k,unsigned id) {
    if(!tracing) return;
    unsigned f=irq_save();
    events[total++%N]=((unsigned)uptime_ms()<<8)|(k<<4)|id;
    irq_restore(f);
}
unsigned idle_ticks(void) { return cpu[SLOTS-1]; }
void account(unsigned old,unsigned next) {
    ++cpu[old];
    ++ticks;
    if(old!=next) { ++switches; trace_event(SWITCH,next); }
}
static void dump(void) {
    unsigned f=irq_save();
    tracing=false;
    unsigned snapshot[SLOTS];
    for(unsigned i=0;i<SLOTS;i++) snapshot[i]=cpu[i];
    unsigned count=ticks,changes=switches;
    irq_restore(f);
    log_number("ticks=",count);
    log_number("switches=",changes);
    for(unsigned i=0;i<SLOTS;i++) log_number("cpu=",snapshot[i]);
    unsigned skip=total>N?total-N:0;
    log_number("lost=",skip);
    for(unsigned i=skip;i<total;i++) log_number("event=",events[i%N]);
    log_line("TRACE END");
}
void profile_key(unsigned key) {
    if(key==HUD) {
        visible=!visible;
        tracing=false;
        if(visible) total=0;
        tracing=visible;
        log_number("hud=",visible);
    }
    if(key==DUMP) dump();
    if(key!=BENCH) return;
    // 第二路计数器测量相同次数的开关开销。
    for(unsigned on=0;on<2;on++) {
        tracing=on;
        REG32(TIMER0+0x20)=~0u;
        REG32(TIMER0+0x28)=0x82;
        for(unsigned i=0;i<10000;i++) trace_event(FRAME,0);
        unsigned us=~REG32(TIMER0+0x24);
        REG32(TIMER0+0x28)=0;
        log_number(on?"trace_on_us=":"trace_off_us=",us);
    }
    tracing=false;
    total=0;
}
static void number(int x,int y,unsigned v) {
    static const unsigned bits[]={31599,9362,29671,29647,23497,31183,31215,29257,31727,31695};
    do {
        unsigned b=bits[v%10];
        for(int j=0;j<15;j++) if(b&(1u<<(14-j)))
            rect(x+j%3*2,y+j/3*2,2,2,0xc3ed55);
        x-=8;
    } while((v/=10));
}
bool hud_visible(void) { return visible; }
void overlay(unsigned fps) {
    if(!visible) return;
    struct memory_stats m=memory_stats();
    rect(5,5,470,55,0x29170e);
    label(12,10,"FPS     HEAP KB     FREE PAGES     Q    EMPTY",1,0xffffff);
    unsigned vals[]={fps,m.heap_bytes.used/1024,m.pages.available,water,underruns};
    int ends[]={38,102,182,222,282};
    for(int i=0;i<5;i++) number(ends[i],21,vals[i]);
    label(12,39,"CPU",1,0xffffff);
    for(unsigned i=0;i<SLOTS;i++) {
        unsigned pct=cpu[i]*100ull/(ticks?ticks:1);
        number(60+i*64,38,pct);
        rect(43+i*64,51,pct/2,3,0xffc894);
    }
    label(349,10,policy==0?"RR":policy==1?"FIXED":"FEEDBACK",1,0xffffff);
    if(pressure) label(349,22,"LOAD",1,0xffffff);
}
