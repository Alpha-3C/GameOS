#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

extern char __newlib_start[], __newlib_limit[];

// Private single-threaded newlib arena below the kernel page pool.
void *_sbrk(ptrdiff_t change) {
    static char *cursor = __newlib_start;
    uintptr_t before = (uintptr_t)cursor;
    if (change > (ptrdiff_t)((uintptr_t)__newlib_limit - before) ||
        change < -(ptrdiff_t)(before - (uintptr_t)__newlib_start)) {
        errno = ENOMEM;
        return (void *)-1;
    }
    cursor = (char *)(before + change);
    return (void *)before;
}

void *anonymousMemoryMap(size_t size) {
    return calloc(1, size);
}

void mappedMemoryFree(void *ptr, size_t size) {
    (void)size;
    free(ptr);
}
