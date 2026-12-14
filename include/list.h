#ifndef LIST_H
#define LIST_H

#include "allocator.h"

typedef struct Student {
    unsigned int id;
    char name[11];
    char surname[16];
    unsigned int group;
} Student;

typedef struct Node {
    Student student;
    struct Node *next;
} Node;

typedef struct LinkedList {
    Node *head;
    size_t count;
    allocator_context manager;
} LinkedList;

int list_init(
    LinkedList *list,
    allocator_context manager
);

int list_add(
    LinkedList *list,
    Student student
);

size_t list_remove(
    LinkedList *list,
    unsigned int id
);

void list_print(const LinkedList *list);

void list_deinit(LinkedList *list);

#endif