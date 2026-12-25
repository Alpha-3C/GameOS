#include "snapshot.h"
#include "board.h"
#include "fs.h"
#include "input.h"
#include "irq.h"
#include "replay.h"
#include <mgba/core/core.h>
#include <string.h>

#define SCREEN_BYTES (240*160*4)
#define LIMIT (1024*1024)
#define FORMAT 1
typedef struct {
    uint32_t version,rom,frame,size,image_hash,state_hash;
    uint8_t payload[];
} Snapshot;

static struct mCore *core;
static uint32_t *screen;
static unsigned rom,size;
static uint8_t manual[2][sizeof(Snapshot)+LIMIT+SCREEN_BYTES] __attribute__((aligned(8)));
static Snapshot *slot,*scratch;
static unsigned follow;
#define BUDGET (12u*1024*1024)
#define INTERVAL 15
static uint8_t pool[BUDGET] __attribute__((aligned(8)));
static unsigned stride,capacity,head,count,since;
static bool rewinding;
static uint64_t next_step;
static const char *notice;
static uint64_t until;

static void message(const char *s) {
    notice=s;
    until=uptime_ms()+650;
    log_line(s);
}
const char *snapshot_notice(void) {
    return uptime_ms()<until ? notice : NULL;
}

// 只有游戏线程在帧边界调用。保留原生像素，恢复时不额外推进模拟帧。
static bool capture(Snapshot *s) {
    if(!core->saveState(core,s->payload)) return false;
    s->version=FORMAT;
    s->rom=rom;
    s->frame=core->frameCounter(core);
    s->size=size;
    memcpy(s->payload+size,screen,SCREEN_BYTES);
    s->image_hash=digest(screen,SCREEN_BYTES);
    s->state_hash=digest(s->payload,size);
    return true;
}
static bool valid(const Snapshot *s) {
    return s && s->version==FORMAT && s->rom==rom && s->size==size &&
        s->image_hash==digest(s->payload+size,SCREEN_BYTES) &&
        s->state_hash==digest(s->payload,size);
}
static bool restore(const Snapshot *s) {
    if(!valid(s) || !core->saveState(core,scratch->payload)) return false;
    if(!core->loadState(core,s->payload) || core->frameCounter(core)!=s->frame) {
        if(!core->loadState(core,scratch->payload)) log_line("FAIL: rollback");
        return false;
    }
    memcpy(screen,s->payload+size,SCREEN_BYTES);
    return true;
}
bool snapshots_init(struct mCore *c,uint32_t *pixels,unsigned id) {
    core=c; screen=pixels; rom=id; size=c->stateSize(c);
    scratch=(Snapshot*)manual[0];
    log_number("state_bytes=",size);
    if(!size || size>LIMIT) return false;
    stride=(sizeof(Snapshot)+size+SCREEN_BYTES+7)&~7u;
    capacity=BUDGET/stride;
    log_number("history_capacity=",capacity);
#ifdef FAULT_INJECTION
    Snapshot *bad=(Snapshot*)manual[1];
    if(!capture(bad)) return false;
    bad->rom++;
    if(restore(bad)) return false;
    bad->rom=rom; bad->version++;
    if(restore(bad)) return false;
    bad->version=FORMAT; bad->size--;
    if(restore(bad)) return false;
    bad->size=size; bad->payload[size/2]^=1;
    if(restore(bad)) return false;
    log_line("SAVE rejected corrupt");
#endif
    return true;
}
bool snapshot_key(unsigned key) {
    if(key!=SAVE && key!=LOAD_SAVE) return false;
    if(replay_active()) { message("TAPE BUSY"); return false; }
    if(key==SAVE) {
        if(!capture(scratch)) { message("SAVE ERROR"); return false; }
        // 先写备用区，成功后才发布，失败仍保留原档。
        slot=scratch;
        scratch=(Snapshot*)manual[slot==(Snapshot*)manual[0]];
        message("SAVED");
    } else {
        if(!slot) { message("EMPTY SLOT"); return false; }
        if(!restore(slot)) { message("BAD SAVE"); return false; }
        history_clear();
        message("LOADED");
    }
    log_number("slot_frame=",core->frameCounter(core));
    log_number("slot_image=",digest(screen,SCREEN_BYTES));
    follow=10;
    return key==LOAD_SAVE;
}
void snapshot_frame(void) {
    if(follow && !--follow) log_number("follow=",digest(screen,SCREEN_BYTES));

    if(replay_active() || ++since<INTERVAL) return;
    since=0;
    // head 指向下一个写入位置，池满时复用最旧的槽。
    Snapshot *s=(Snapshot*)(pool+stride*head);
    if(!capture(s)) {
        history_clear();
        message("HISTORY ERROR");
        return;
    }
    head=(head+1)%capacity;
    if(count<capacity) ++count;
    else if(head==1) log_number("overwrite=",s->frame);
}

void history_clear(void) {
    head=count=since=follow=0;
    rewinding=false;
    notice=NULL;
}

bool rewind_step(bool held) {
    if(!held || replay_active()) {
        if(rewinding) {
            log_number("branch=",core->frameCounter(core));
            log_number("remaining=",count);
            notice=NULL;
        }
        rewinding=false;
        return false;
    }
    if(!rewinding) {
        next_step=0;
        rewinding=true;
        log_number("history=",count);
        follow=0;
    }
    if(uptime_ms()<next_step) return true;
    next_step=uptime_ms()+90;
    unsigned frame=core->frameCounter(core);
    // 出栈即放弃未来分支。跳过与当前帧相同的采样。
    while(count) {
        unsigned index=(head+capacity-1)%capacity;
        Snapshot *s=(Snapshot*)(pool+stride*index);
        if(s->frame<frame) {
            if(!restore(s)) { history_clear(); message("BAD HISTORY"); return false; }
            log_number("rewound=",s->frame);
            notice="REWIND";
            until=uptime_ms()+700;
        }
        head=index;
        --count;
        since=0;
        if(s->frame<frame) return true;
    }
    if(!notice || strcmp(notice,"OLDEST")) message("OLDEST");
    until=uptime_ms()+700;
    return true;
}
