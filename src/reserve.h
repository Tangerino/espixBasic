/* SPDX-License-Identifier: MIT */
#ifndef ESPIXBASIC_RESERVE_H
#define ESPIXBASIC_RESERVE_H

#include <stdint.h>
#include <stdlib.h>

/* Grow an array without sacrificing its contents on failure. Retry without
 * spare capacity when a nearly full heap can still fit the actual request. */
static inline void *reserve_array(void *data, size_t *capacity, size_t needed,
                                  size_t initial, size_t element_size) {
    if (needed <= *capacity) return data;
    size_t max_count = SIZE_MAX / element_size;
    if (needed > max_count) return NULL;
    size_t count = initial;
    if (*capacity) {
        size_t extra = *capacity / 2;
        count = extra > max_count - *capacity ? needed : *capacity + extra;
    }
    if (count < needed || count > max_count) count = needed;
    void *larger = realloc(data, count * element_size);
    if (!larger && count > needed) {
        count = needed;
        larger = realloc(data, count * element_size);
    }
    if (larger) *capacity = count;
    return larger;
}

#endif
