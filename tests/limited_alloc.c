/* SPDX-License-Identifier: MIT */
/* Test binary only. Limit individual allocations to exercise both exact-size
 * growth and persistent allocation failures through the normal CLI. */
#include <stddef.h>

#define MAX_ALLOCATION 65536u

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);

void *__wrap_malloc(size_t size) {
    return size > MAX_ALLOCATION ? NULL : __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size) {
    return size && count > MAX_ALLOCATION / size ? NULL : __real_calloc(count, size);
}

void *__wrap_realloc(void *ptr, size_t size) {
    return size > MAX_ALLOCATION ? NULL : __real_realloc(ptr, size);
}
