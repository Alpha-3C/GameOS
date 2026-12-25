#include "sync.h"

// 关 IRQ 避免本核持锁时被抢占。原子交换让同一把锁只有一个赢家。
unsigned spin_lock_irqsave(SpinLock *lock) {
    unsigned flags = irq_save();
    while (atomic_exchange_explicit(&lock->held, true, memory_order_acquire)) {
        // 等待时只读，避免反复写同一个内存位置。
        while (atomic_load_explicit(&lock->held, memory_order_relaxed)) {}
    }
    return flags;
}

void spin_unlock_irqrestore(SpinLock *lock, unsigned flags) {
    atomic_store_explicit(&lock->held, false, memory_order_release);
    irq_restore(flags);
}

// 快路径：仅当 count 仍等于 n 且 n > 0 时才扣减。失败后 n 自动更新。
bool sem_try(Semaphore *s) {
    unsigned n = atomic_load_explicit(&s->count, memory_order_relaxed);
    while (n != 0) {
        if (atomic_compare_exchange_weak_explicit(&s->count, &n, n - 1,
                memory_order_acquire, memory_order_relaxed))
            return true;
    }
    return false;
}

void sem_wait(Semaphore *s) {
    if (sem_try(s)) return;

    unsigned flags = spin_lock_irqsave(&s->guard);
    // 第一次检查和拿到队列锁之间可能有人 post，必须再查一次。
    if (sem_try(s)) {
        spin_unlock_irqrestore(&s->guard, flags);
        return;
    }
    unsigned tail = (s->head + s->waiting) % (WORKERS + 1);
    s->ids[tail] = thread_id();
    ++s->waiting;
    park(&s->guard, flags);

    // 直接交接不经过 count。用同一把锁的 acquire 接收发布者的写入。
    flags = spin_lock_irqsave(&s->guard);
    spin_unlock_irqrestore(&s->guard, flags);
}

void sem_post(Semaphore *s) {
    unsigned flags = spin_lock_irqsave(&s->guard);
    if (s->waiting) {
        unsigned id = s->ids[s->head];
        s->head = (s->head + 1) % (WORKERS + 1);
        --s->waiting;
        unpark(id);  // 直接交给队首，不把令牌放回公共计数。
    } else {
        atomic_fetch_add_explicit(&s->count, 1, memory_order_release);
    }
    spin_unlock_irqrestore(&s->guard, flags);
}

bool lock(Mutex *m) {
    unsigned me = thread_id() + 1;
    if (atomic_load_explicit(&m->owner, memory_order_relaxed) == me)
        return false;
    sem_wait(&m->gate);  // count 从 1 CAS 到 0 即获得互斥权。
    atomic_store_explicit(&m->owner, me, memory_order_relaxed);
    return true;
}

bool unlock(Mutex *m) {
    unsigned me = thread_id() + 1;
    if (!atomic_compare_exchange_strong_explicit(&m->owner, &me, 0,
            memory_order_relaxed, memory_order_relaxed))
        return false;
    sem_post(&m->gate);  // 共享数据由 gate 的 release/acquire 发布。
    return true;
}

// 信号量管理容量。数组和下标由另一把短锁保护，等待与通知都在锁外。
void send_msg(Channel *q, unsigned v) {
    sem_wait(&q->empty);
    unsigned flags = spin_lock_irqsave(&q->guard);
    q->data[q->in++ % DEPTH] = v;
    spin_unlock_irqrestore(&q->guard, flags);
    sem_post(&q->full);
}

static unsigned take(Channel *q) {
    unsigned flags = spin_lock_irqsave(&q->guard);
    unsigned v = q->data[q->out++ % DEPTH];
    spin_unlock_irqrestore(&q->guard, flags);
    sem_post(&q->empty);
    return v;
}

unsigned receive(Channel *q) {
    sem_wait(&q->full);
    return take(q);
}

bool try_receive(Channel *q, unsigned *v) {
    if (!sem_try(&q->full)) return false;
    *v = take(q);
    return true;
}
