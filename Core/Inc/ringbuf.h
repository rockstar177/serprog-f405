#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>

#ifndef RB_SIZE
#define RB_SIZE 256
#endif //RB_SIZE

static_assert ((RB_SIZE > 0) && ((RB_SIZE & (RB_SIZE - 1)) == 0), "N must be a power of 2");

typedef struct
{
    uint8_t buf[RB_SIZE];
    volatile uint32_t head;
    volatile uint32_t tail;
}ringbuf_t;


uint32_t rb_count(const ringbuf_t *rb);
void rb_init(ringbuf_t *rb);
bool rb_put(ringbuf_t *rb, uint8_t b);
bool rb_get(ringbuf_t *rb, uint8_t *b);