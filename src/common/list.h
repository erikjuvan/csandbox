#ifndef LIST_H
#define LIST_H

#include <stddef.h>

typedef struct ListNode {
    void *data;
    struct ListNode *next;
} ListNode;

typedef struct {
    ListNode *head;
    ListNode *tail;
    size_t size;
} List;

/**
 * @brief Initialize an empty list.
 */
void list_init(List *list);

/**
 * @brief Append an element to the end of the list.
 */
void list_push_back(List *list, void *data);

/**
 * @brief Remove the first element matching a given pointer (shallow compare).
 * @return 1 if removed, 0 if not found.
 */
int list_remove(List *list, void *data);

/**
 * @brief Free all nodes (does not free user data).
 */
void list_clear(List *list);

/**
 * @brief Iterate through the list.
 */
#define list_foreach(list, node) \
    for (ListNode *node = (list)->head; node != NULL; node = node->next)

#endif // LIST_H
