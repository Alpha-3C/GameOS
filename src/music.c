#include "fs.h"
#include "board.h"
#include "thread.h"
#include "music.h"
#include "policy.h"
#include "sync.h"

#ifdef LIVE
static const uint16_t *song,*song_end;
#else
extern const uint16_t song[], song_end[];
#endif
#define CAP 4096u
static uint16_t ring[CAP];
static unsigned source;
static unsigned played;
static atomic_uint loops;
static atomic_bool paused;
static bool started;

// 以 512 个样本为一块，双队列传递所有权，避免拷贝整块消息。
#define BLOCK 512
static Semaphore refill;
static Channel free_blocks=CHANNEL_INIT, ready=CHANNEL_INIT;
static void producer(void) {
    const unsigned length=((uintptr_t)song_end-(uintptr_t)song)/2;
    for (;;) {
        unsigned id=receive(&free_blocks);
        for (unsigned i=0;i<BLOCK;i++) {
            ring[id*BLOCK+i]=song[source++];
            if(source==length) source=0;
        }
        unsigned f=irq_save();
        send_msg(&ready,id);
        ++water;
        irq_restore(f);
        if (water>=6) sem_wait(&refill);
    }
}
static void player(void) {
    const unsigned length=((uintptr_t)song_end-(uintptr_t)song)/2;
    unsigned at=BLOCK,id=0;
    for (;;) {
        for (unsigned n = 0; n < 1024 && (REG32(AACI + 8) & 8); ++n) {
            uint32_t sample = 0;
            if (!paused) {
                if (at==BLOCK) {
                    if(!try_receive(&ready,&id)) {
                        ++underruns;
                        id=receive(&ready);
                    }
                    unsigned f=irq_save();
                    if (--water==2) sem_post(&refill);
                    irq_restore(f);
                    at=0;
                }
                sample=ring[id*BLOCK+at++];
                if(at==BLOCK) send_msg(&free_blocks,id);
                if (++played == length) { played = 0; ++loops; }
            }
            REG32(AACI + 0x90) = sample | (sample << 16);
        }
        // 每批最多 1024 帧（约 21 ms），留出调度余量给模拟器。
        sleep_ms(5);
    }
}

bool music_start(void) {
    if (started) return false;
#ifdef LIVE
    File pcm=lookup("loop.pcm");
    if(!pcm.data || pcm.size%2) return false;
    song=(const uint16_t*)pcm.data;
    song_end=song+pcm.size/2;
#endif
    REG32(AACI + 0x78) = 1;
    REG32(AACI + 4) = 1 | (3 << 3) | (1 << 15) | (1 << 16);
    for (unsigned i=0;i<DEPTH;i++) send_msg(&free_blocks,i);
    started = thread_create(producer) && thread_create(player);
    return started;
}

void music_toggle(void) { paused = !paused; }
bool music_paused(void) { return paused; }
unsigned music_loops(void) { return loops; }
