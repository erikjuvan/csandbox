#include "queue.h"
#include <stdlib.h>

void queue_init(Queue *q) {
    list_init(&q->list);
}

void queue_push(Queue *q, void *data) {
    list_push_back(&q->list, data);
}

void *queue_pop(Queue *q) {
    if (!q->list.head)
        return NULL;

    ListNode *node = q->list.head;
    void *data = node->data;

    q->list.head = node->next;
    if (!q->list.head)
        q->list.tail = NULL;

    free(node);
    q->list.size--;
    return data;
}

size_t queue_size(Queue *q) {
    return q->list.size;
}

int queue_empty(Queue *q) {
    return q->list.size == 0;
}

void queue_clear(Queue *q) {
    list_clear(&q->list);
}
