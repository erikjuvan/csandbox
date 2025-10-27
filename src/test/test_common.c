#include "queue.h"
#include <stdio.h>

int main(void)
{
    Queue q;
    queue_init(&q);

    int a = 10, b = 20, c = 30;

    queue_push(&q, &a);
    queue_push(&q, &b);
    queue_push(&q, &c);

    while (!queue_empty(&q)) {
        int *v = queue_pop(&q);
        printf("Popped: %d\n", *v);
    }

    return 0;
}
