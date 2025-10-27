#include "list.h"
#include <stdlib.h>

void list_init(List *list) {
    list->head = list->tail = NULL;
    list->size = 0;
}

void list_push_back(List *list, void *data) {
    ListNode *node = malloc(sizeof(ListNode));
    if (!node) return;
    node->data = data;
    node->next = NULL;

    if (list->tail) {
        list->tail->next = node;
    } else {
        list->head = node;
    }
    list->tail = node;
    list->size++;
}

int list_remove(List *list, void *data) {
    ListNode *prev = NULL;
    ListNode *curr = list->head;

    while (curr) {
        if (curr->data == data) {
            if (prev) prev->next = curr->next;
            else list->head = curr->next;

            if (curr == list->tail)
                list->tail = prev;

            free(curr);
            list->size--;
            return 1;
        }
        prev = curr;
        curr = curr->next;
    }
    return 0;
}

void list_clear(List *list) {
    ListNode *curr = list->head;
    while (curr) {
        ListNode *next = curr->next;
        free(curr);
        curr = next;
    }
    list->head = list->tail = NULL;
    list->size = 0;
}
