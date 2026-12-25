#include "memory.h"
#include "irq.h"

extern char __pages_start[], __pages_end[];
static uint32_t bitmap[128u * 1024 * 1024 / PAGE_SIZE / 32];
static struct memory_stats stats;
static unsigned hint;

// 页池前 256 页专供内核堆，不能再由 page_free 归还。
#define RESERVED (HEAP_SIZE / PAGE_SIZE)
struct block {
    size_t bytes;
    bool free;
};
_Static_assert(sizeof(struct block) == 8, "ARM heap alignment");
static struct block *head;
static uintptr_t heap_end;

static void charge(struct usage *pool, size_t n) {
    pool->used += n;
    pool->available -= n;
    if (pool->used > pool->peak) pool->peak = pool->used;
}

bool memory_init(void) {
    if (head) return false;
    stats.pages.total = ((uintptr_t)__pages_end - (uintptr_t)__pages_start) / PAGE_SIZE;
    if (stats.pages.total < RESERVED) return false;
    stats.pages.available = stats.pages.total;
    for (unsigned i = 0; i < RESERVED; i++) bitmap[i / 32] |= 1u << (i % 32);
    hint = RESERVED;
    charge(&stats.pages, RESERVED);
    head = (struct block *)__pages_start;
    heap_end = (uintptr_t)head + HEAP_SIZE;
    *head = (struct block){HEAP_SIZE - sizeof(*head), true};
    stats.heap_bytes.total = head->bytes;
    stats.heap_bytes.available = head->bytes;
    return true;
}

struct memory_stats memory_stats(void) {
    unsigned flags = irq_save();
    struct memory_stats copy = stats;
    irq_restore(flags);
    return copy;
}

void *page_alloc(void) {
    // hint 之前的页都已占用，释放较早的页时再回退。
    unsigned flags = irq_save();
    while (hint < stats.pages.total && (bitmap[hint / 32] & (1u << (hint % 32)))) hint++;
    void *ptr = NULL;
    if (hint < stats.pages.total) {
        bitmap[hint / 32] |= 1u << (hint % 32);
        charge(&stats.pages, 1);
        ptr = (void *)((uintptr_t)__pages_start + PAGE_SIZE * hint++);
    }
    irq_restore(flags);
    return ptr;
}

bool page_free(void *ptr) {
    uintptr_t addr = (uintptr_t)ptr;
    if (addr < heap_end || addr >= (uintptr_t)__pages_end || addr % PAGE_SIZE) return false;
    unsigned i = (addr - (uintptr_t)__pages_start) / PAGE_SIZE;
    unsigned flags = irq_save();
    uint32_t mask = 1u << (i % 32);
    bool live = bitmap[i / 32] & mask;
    if (live) {
        bitmap[i / 32] &= ~mask;
        stats.pages.used--;
        stats.pages.available++;
        if (hint > i) hint = i;
    }
    irq_restore(flags);
    return live;
}

static struct block *next(struct block *b) {
    uintptr_t addr = (uintptr_t)(b + 1) + b->bytes;
    return addr < heap_end ? (struct block *)addr : NULL;
}

void *kmalloc(size_t bytes) {
    // 首次适配。先排除超大请求，避免向上对齐时整数溢出。
    if (!bytes || bytes > HEAP_SIZE - sizeof(*head)) return NULL;
    bytes = (bytes + 7u) & ~7u;
    unsigned flags = irq_save();
    void *ptr = NULL;
    for (struct block *b = head; b; b = next(b)) {
        if (!b->free || b->bytes < bytes) continue;
        if (b->bytes - bytes >= sizeof(*b) + 8) {
            size_t rest = b->bytes - bytes - sizeof(*b);
            stats.heap_bytes.available -= sizeof(*b);
            b->bytes = bytes;
            *next(b) = (struct block){rest, true};
        }
        b->free = false;
        charge(&stats.heap_bytes, b->bytes);
        ptr = b + 1;
        break;
    }
    irq_restore(flags);
    return ptr;
}

static void merge_right(struct block *b) {
    struct block *right = next(b);
    if (right && right->free) {
        b->bytes += sizeof(*right) + right->bytes;
        stats.heap_bytes.available += sizeof(*right);
    }
}

bool kfree(void *ptr) {
    // 从可信块头遍历，拒绝块内部地址。先合并右邻，再尝试左邻。
    unsigned flags = irq_save();
    bool ok = false;
    struct block *prev = NULL;
    for (struct block *b = head; b; prev = b, b = next(b)) {
        if (b + 1 != ptr || b->free) continue;
        stats.heap_bytes.used -= b->bytes;
        stats.heap_bytes.available += b->bytes;
        b->free = true;
        merge_right(b);
        if (prev && prev->free) merge_right(prev);
        ok = true;
        break;
    }
    irq_restore(flags);
    return ok;
}
