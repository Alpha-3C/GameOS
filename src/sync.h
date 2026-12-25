#pragma once
#include "thread.h"
#include "irq.h"
#include <stdatomic.h>

// 零初始化即未上锁。只保护短临界区，不能持锁等待线程运行。
typedef struct { atomic_bool held; } SpinLock;
unsigned spin_lock_irqsave(SpinLock *);
void spin_unlock_irqrestore(SpinLock *, unsigned flags);

typedef struct {
    atomic_uint count;
    SpinLock guard;
    unsigned head, waiting, ids[WORKERS+1];
} Semaphore;
typedef struct { Semaphore gate; atomic_uint owner; } Mutex;
#define MUTEX_INIT { .gate = {.count=1} }
void sem_wait(Semaphore *);
bool sem_try(Semaphore *);
void sem_post(Semaphore *);
bool lock(Mutex *);
bool unlock(Mutex *);
#define DEPTH 8
typedef struct {
    Semaphore empty, full;
    SpinLock guard;
    unsigned data[DEPTH], in, out;
} Channel;
#define CHANNEL_INIT { .empty = {.count=DEPTH} }
void send_msg(Channel *, unsigned);
unsigned receive(Channel *);
bool try_receive(Channel *, unsigned *);
unsigned thread_id(void);
void park(SpinLock *guard, unsigned flags);
void unpark(unsigned id);
