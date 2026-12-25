#include "board.h"
#include "memory.h"
#include "irq.h"

#define CHECK(expr) do { if (!(expr)) { log_line("FAIL: " #expr); return; } } while (0)

#if defined(TEST_SCHED)
#include "thread.h"
static volatile unsigned spins, done, worst;
static void busy(void) {
    while (!done) ++spins;
}
static void sleeper(void) {
    for (int i = 0; i < 20; ++i) {
        unsigned before = spins;
        uint64_t start = uptime_ms();
        sleep_ms(5);
        unsigned dt = uptime_ms() - start;
        CHECK(dt >= 5 && dt <= 12 && spins != before);
        if (dt > worst) worst = dt;
    }
    done = 1;
}
static void finish(void) {}
void probe(void) {
    unsigned flags = irq_save();
    CHECK(!thread_create(NULL) && thread_create(busy) && thread_create(sleeper));
    for (unsigned i = 2; i < WORKERS; i++) CHECK(thread_create(finish));
    CHECK(!thread_create(finish));
    irq_restore(flags);
    while (!done) __asm__ volatile("wfi");
    sleep_ms(10);
    CHECK(thread_create(finish));
    log_number("worst_ms=", worst);
    log_number("spins=", spins);
    log_line("SCHED: preempted");
}
#elif defined(TEST_PAGE)
static unsigned *pages[32768];
void probe(void) {
    struct usage start = memory_stats().pages;
    unsigned n = start.total - start.used;
    CHECK(n > 10000 && n <= 32768);
    for (unsigned i = 0; i < n; i++) {
        pages[i] = page_alloc();
        CHECK(pages[i] && !((uintptr_t)pages[i] % PAGE_SIZE));
        pages[i][0] = i;
        pages[i][PAGE_SIZE / 4 - 1] = ~i;
    }
    CHECK(!page_alloc() && memory_stats().pages.used == start.total);
    CHECK(!memory_stats().pages.available);
    CHECK(!page_free(NULL) && !page_free(pages[0] + 1));
    CHECK(!page_free((void *)((uintptr_t)pages[0] - PAGE_SIZE)));
    for (unsigned i = 0; i < n; i++) {
        CHECK(pages[i][0] == i && pages[i][PAGE_SIZE / 4 - 1] == ~i);
        CHECK(page_free(pages[i]) && !page_free(pages[i]));
    }
    CHECK(page_alloc() == pages[0] && page_free(pages[0]));
    CHECK(memory_stats().pages.used == start.used && memory_stats().pages.peak == start.total);
    log_number("pages=", n);
    log_line("PAGE: recovered");
}
#elif defined(TEST_HEAP)
void probe(void) {
    size_t capacity = memory_stats().heap_bytes.total;
    CHECK(!kmalloc(0) && !kmalloc(SIZE_MAX) && !kfree(NULL));
    char *a = kmalloc(3), *b = kmalloc(16), *c = kmalloc(25);
    CHECK(a && b && c && !(((uintptr_t)a | (uintptr_t)b | (uintptr_t)c) & 7));
    CHECK(memory_stats().heap_bytes.used == 56 && !kfree(a + 1));
    CHECK(memory_stats().heap_bytes.available == capacity - 56 - 3 * 8);
    b[15] = 42;
    CHECK(kfree(a) && !kfree(a) && kfree(c) && b[15] == 42);
    CHECK(!kmalloc(capacity) && kfree(b) && !kfree(b));
    void *whole = kmalloc(capacity);
    CHECK(whole == a && !kmalloc(1) && kfree(whole));
    CHECK(!memory_stats().heap_bytes.used && memory_stats().heap_bytes.peak == capacity);
    CHECK(memory_stats().heap_bytes.available == capacity);
    log_number("heap=", capacity);
    log_line("HEAP: merged");
}
#elif defined(TEST_IRQ)
static void dummy(void) {}
void probe(void) {
    CHECK(!irq_register(TIMER_IRQ, dummy) && !irq_register(96, dummy));
    CHECK(!irq_register(31, dummy) && !irq_register(35, NULL));
    CHECK(irq_register(35, dummy) && !irq_register(35, dummy));
    // 第二路计数器自由递减，不开中断，对照 100 次 tick 的耗时。
    REG32(TIMER0 + 0x20) = UINT32_MAX;
    REG32(TIMER0 + 0x28) = 0x82;
    uint64_t start = uptime_ms();
    while (uptime_ms() - start < 100) __asm__ volatile("wfi");
    unsigned elapsed = UINT32_MAX - REG32(TIMER0 + 0x24);
    REG32(TIMER0 + 0x28) = 0;
    log_number("elapsed_us=", elapsed);
    CHECK(elapsed >= 95000 && elapsed <= 150000);
    unsigned flags = irq_save();
    uint64_t frozen = uptime_ms();
    // 只屏蔽 CPU 接收，定时器仍应置位原始中断状态。
    while (!(REG32(TIMER0 + 0x10) & 1)) {}
    CHECK(uptime_ms() == frozen);
    irq_restore(flags);
    while (uptime_ms() - frozen < 10) __asm__ volatile("wfi");
    log_number("ticks=", uptime_ms() - start);
    log_line("IRQ: resumed");
}
#elif defined(TEST_FAULT)
extern char fault_site[];
void probe(void) {
    log_number("target=", (uintptr_t)fault_site);
    __asm__ volatile(".global fault_site\nfault_site: udf #0");
    log_line("FAIL: exception returned");
}
#endif
