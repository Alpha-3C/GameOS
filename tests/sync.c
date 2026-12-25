#include "board.h"
#include "sync.h"
#define CHECK(x) do {if (!(x)) {log_line("FAIL: " #x);return;}} while(0)
static Channel q=CHANNEL_INIT;
static Mutex m=MUTEX_INIT;
static Semaphore done;
static atomic_uint counter;
static SpinLock spin;
static unsigned safe, spins;
static atomic_uint unsafe;
static Semaphore snapshot_ready, resume_worker, fifo, ack;
static unsigned received;

// 持有同一把队列锁读取状态，避免靠固定延时猜测线程是否已经入队。
static void wait_for_queue(Semaphore *s, unsigned expected) {
    for (;;) {
        unsigned flags = spin_lock_irqsave(&s->guard);
        unsigned n = s->waiting;
        spin_unlock_irqrestore(&s->guard, flags);
        if (n == expected) return;
        sleep_ms(1);
    }
}
static void first(void)  { sem_wait(&fifo); received=1; sem_post(&ack); }
static void second(void) { sem_wait(&fifo); received=2; sem_post(&ack); }

static void worker(void) {
    // 单独的原子读、写仍然会丢失更新。强制主线程在两步之间加一。
    unsigned snapshot=unsafe;
    sem_post(&snapshot_ready);
    sem_wait(&resume_worker);
    unsafe=snapshot+1;
    for(unsigned i=0;i<5000;i++) {
        atomic_fetch_add(&counter,1);
        unsigned f=spin_lock_irqsave(&spin);
        ++spins;
        spin_unlock_irqrestore(&spin,f);
    }
    CHECK(!unlock(&m));
    CHECK(lock(&m));
    ++safe;
    CHECK(unlock(&m));
    for(unsigned i=0;i<64;i++) send_msg(&q,i);
    sem_post(&done);
}
void probe(void) {
    unsigned v=0;
    CHECK(!try_receive(&q,&v) && lock(&m) && !lock(&m));
    CHECK(thread_create(worker));
    sem_wait(&snapshot_ready);
    ++unsafe;
    sem_post(&resume_worker);
    for(unsigned i=0;i<5000;i++) atomic_fetch_add(&counter,1);
    wait_for_queue(&m.gate,1);
    CHECK(unsafe==1 && safe==0 && spins==5000);
    ++safe;
    CHECK(unlock(&m));
    wait_for_queue(&q.empty,1);
    for(unsigned i=0;i<64;i++) CHECK(receive(&q)==i);
    sem_wait(&done);
    CHECK(safe==2 && counter==10000 && !sem_try(&done));
    v=10000;
    CHECK(atomic_compare_exchange_strong(&counter,&v,10001));
    CHECK(!atomic_compare_exchange_strong(&counter,&v,0) && v==10001);
    sem_post(&fifo);
    sem_post(&fifo);
    CHECK(sem_try(&fifo) && sem_try(&fifo) && !sem_try(&fifo));
    CHECK(thread_create(first));
    wait_for_queue(&fifo,1);
    CHECK(thread_create(second));
    wait_for_queue(&fifo,2);
    for (unsigned i=1;i<=2;i++) {
        unsigned flags=irq_save();
        sem_post(&fifo);
        bool stolen=sem_try(&fifo); // 被唤醒者尚未运行，后来者也拿不到令牌。
        irq_restore(flags);
        CHECK(!stolen);
        sem_wait(&ack);
        CHECK(received==i);
    }
    CHECK(lock(&m) && unlock(&m));
    log_line("SYNC: CAS, FIFO handoff and reacquire passed");
    log_line("SYNC: passed");
}
