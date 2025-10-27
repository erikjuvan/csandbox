#ifndef QUEUE_H
#define QUEUE_H

#include <stddef.h>
#include "list.h"

typedef struct {
    List list;
} Queue;

/**
 * @brief Initialize a queue.
 */
void queue_init(Queue *q);

/**
 * @brief Enqueue an item at the back.
 */
void queue_push(Queue *q, void *data);

/**
 * @brief Dequeue an item from the front.
 * @return The dequeued data pointer, or NULL if empty.
 */
void *queue_pop(Queue *q);

/**
 * @brief Get number of elements.
 */
size_t queue_size(Queue *q);

/**
 * @brief Check if the queue is empty.
 */
int queue_empty(Queue *q);

/**
 * @brief Free all nodes (does not free user data).
 */
void queue_clear(Queue *q);

#endif // QUEUE_H
