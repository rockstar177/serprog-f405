#include <stdint.h>
#include <stdbool.h>
#include "ringbuf.h"

uint32_t rb_count(const ringbuf_t *rb);
void rb_init(ringbuf_t *rb)
{
    rb->head = 0;
    rb->tail = 0;
}
bool rb_put(ringbuf_t *rb, uint8_t b)
{
    if(rb_count(rb) == RB_SIZE)
        return false;
    rb->buf[rb->head & (RB_SIZE - 1)] = b;
    rb->head++;
    return true;
}
bool rb_get(ringbuf_t *rb, uint8_t *b)
{
    if(rb_count(rb) == 0)
        return false;
    *b = rb->buf[rb->tail & (RB_SIZE - 1)];
    rb->tail++;
    return true;
}
uint32_t rb_count(const ringbuf_t *rb)
{
    return rb->head - rb->tail;
}