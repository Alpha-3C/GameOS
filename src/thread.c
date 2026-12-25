#include "profile.h"
#include "thread.h"
#include "sync.h"
#include "policy.h"
#include "irq.h"
#include "memory.h"

#define STACK_BYTES (64 * 1024)
#define IDLE (WORKERS + 1)
enum state { EMPTY, READY, SLEEPING, BLOCKED, EXITING };
struct thread {
    uint32_t *sp;
    void *stack;
    uint64_t wake;
    bool waking;
    volatile enum state state;
};

// 0 号沿用启动栈，最后一项是所有线程休眠时的空闲线程。
static struct thread tasks[IDLE + 1] = { [0] = {.state = READY} };
static unsigned current, age[IDLE];
static bool boost;
static uint32_t idle_stack[256] __attribute__((aligned(8)));

static void idle(void) { for (;;) __asm__ volatile("wfi"); }

static void finish(void) {
    tasks[current].state = EXITING;
    idle();
}

// 合成与 start.S 相同的现场，首次恢复时直接进入 entry。
static uint32_t *frame(uint32_t *top, void (*entry)(void)) {
    uint32_t *sp = top - 16;
    for (int i = 0; i < 13; i++) sp[i] = 0;
    sp[13] = (uintptr_t)finish;
    sp[14] = (uintptr_t)entry;
    sp[15] = 0x53; // SVC，允许 IRQ
    return sp;
}

bool thread_create(void (*entry)(void)) {
    if (!entry) return false;
    unsigned flags = irq_save();
    bool ok = false;
    for (unsigned i = 1; i < IDLE; i++) {
        struct thread *t = &tasks[i];
        if (t->state != EMPTY) continue;
        // 固定槽位缓存栈，避免在 IRQ 中分配或回收。
        if (!t->stack) t->stack = kmalloc(STACK_BYTES);
        if (!t->stack) break;
        t->sp = frame((uint32_t *)t->stack + STACK_BYTES / 4, entry);
        t->state = READY;
        ok = true;
        break;
    }
    irq_restore(flags);
    return ok;
}

void sleep_ms(unsigned ms) {
    struct thread *t = &tasks[current];
    unsigned flags = irq_save();
    t->wake = uptime_ms() + (ms ? ms : 1); //即使传入0，也至少等待一个tick
    t->state = SLEEPING;
    irq_restore(flags);
    while (t->state == SLEEPING) __asm__ volatile("wfi");
}

// 每个时钟 tick 轮转一次。固定长度循环队列跳过未就绪项。
uint32_t *schedule(uint32_t *sp) {
    tasks[current].sp = sp;
    if (tasks[current].state == EXITING) tasks[current].state = EMPTY;
    uint64_t now = uptime_ms();
    for (unsigned i = 0; i < IDLE; i++)
        if (tasks[i].state == SLEEPING && now >= tasks[i].wake)
            { tasks[i].state = READY; tasks[i].waking=true; trace_event(WAKE,i); }
    // LIVE 启动顺序固定：0 游戏，1 生产，2 播放，3 压力。
    if(water<=2) boost=true;
    if(water>=6) boost=false;
    unsigned best=IDLE, score=0;
    for(unsigned n=1;n<=IDLE;n++) {
        unsigned i=((current==IDLE?IDLE-1:current)+n)%IDLE;
        if(tasks[i].state!=READY) { age[i]=0; continue; }
        unsigned priority=1;
        if(policy==1 && (i==1 || i==2)) priority=2;
        if(policy==2 && boost && i==1) priority=3;
        if(policy==2 && i==2 && age[i]>=1) priority=2;
        // 等待超过八个 tick 后优先按等待时间排序，避免饥饿。
        if(age[i]>=8) priority=age[i]+4;
        if(priority>score) { best=i; score=priority; }
        ++age[i];
    }
    if(best!=IDLE) {
        if(tasks[best].waking) {
            unsigned delay=now-tasks[best].wake;
            if(delay>max_delay) max_delay=delay;
            tasks[best].waking=false;
        }
        age[best]=0;
        account(current,best);
        current=best;
        return tasks[best].sp;
    }
    if (!tasks[IDLE].sp) tasks[IDLE].sp = frame(idle_stack + 256, idle);
    account(current,IDLE);
    current = IDLE;
    return tasks[IDLE].sp;
}

unsigned thread_id(void) { return current; }
void park(SpinLock *guard, unsigned flags) {
    struct thread *t=&tasks[current];
    t->state=BLOCKED;
    // 先登记阻塞，再放开等待队列。睡眠期间绝不持有自旋锁。
    spin_unlock_irqrestore(guard, flags);
    while(t->state==BLOCKED) __asm__ volatile("wfi" ::: "memory");
}
void unpark(unsigned id) {
    tasks[id].wake=uptime_ms();
    trace_event(WAKE,id);
    tasks[id].waking=true;
    tasks[id].state=READY;
}
