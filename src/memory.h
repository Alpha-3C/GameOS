#pragma once
#include <stdbool.h>
#include <stddef.h>

#define PAGE_SIZE 4096u
#define HEAP_SIZE (1024u * 1024u)

struct usage {
    size_t total, used, available, peak;
};
struct memory_stats {
    struct usage pages, heap_bytes;
};

bool memory_init(void);
void *page_alloc(void);
bool page_free(void *ptr);
void *kmalloc(size_t bytes);
bool kfree(void *ptr);
struct memory_stats memory_stats(void);
