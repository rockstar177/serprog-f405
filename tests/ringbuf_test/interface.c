#include <stdio.h>
#include "ringbuf.h"

#define CHECK(n, cond)\
    if(!(cond))\
    {\
        printf("FAIL: %d\n",n);\
        return 1;\
    }
    
int main(void)
{
    ringbuf_t rb;
    uint8_t x = 0;
    rb_init(&rb);
    CHECK(1, rb_count(&rb) == 0);

    // Проверка 2: заполнить буфер до конца
    for (int i = 1; i <= 8; i++)
        CHECK(2, rb_put(&rb, i));        // в пустой/неполный — должно получиться
    CHECK(2, rb_count(&rb) == 8);        // теперь там 8 байт
    CHECK(2, !rb_put(&rb, 9));           // в полный — НЕ должно получиться

    // Проверка 3: вычитать всё и сравнить
    for (int i = 1; i <= 8; i++) {
        CHECK(3, rb_get(&rb, &x));       // забрать получилось
        CHECK(3, x == i);                // и это тот байт, что клали
    }
    CHECK(3, !rb_get(&rb, &x));          // из пустого — НЕ должно получиться
    for(int i = 0; i < 1000; i++)
    {
        unsigned char y =i;
        CHECK(4, rb_put(&rb, (i & 0xff)));
        rb_get(&rb,&y);
        CHECK(4,y == (i & 0xFF));
    }
    rb.head=rb.tail = 0xFFFFFFFC;
    for (int i = 0; i < 6; i++)
        CHECK(5, rb_put(&rb, i));
    CHECK(6, rb.head == 2);
    CHECK(7, rb_count(&rb) == 6);
    for (uint8_t i = 0; i < 6; i++)
    {
        CHECK(8,rb_get(&rb, &x));
        CHECK(9, x == i);
    }
    CHECK(10, rb_count(&rb) == 0);
    printf("OK\n");
    return 0;
}
