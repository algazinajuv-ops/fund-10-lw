#include "list.h"
#include <stdio.h>
#include <string.h>


int list_init(
    LinkedList *list,
    allocator_context manager
) {
    if (list == NULL || manager == NULL) {
        return -1;
    }

    list->head = NULL;
    list->count = 0;
    list->manager = manager;

    return 0;
}


static int compare_students(
    const Student *a,
    const Student *b
) {
    if (a->group < b->group) {
        return -1;
    }

    if (a->group > b->group) {
        return 1;
    }

    return strcmp(a->surname, b->surname);
}


int list_add(
    LinkedList *list,
    Student student
) {
    if (list == NULL || list->manager == NULL) {
        return -1;
    }

    allocator_block memory = NULL;

    if (allocator_malloc(
        list->manager,
        sizeof(Node),
        &memory
    ) != 0) {
        return -1;
    }

    Node *new_node = memory;

    new_node->student = student;
    new_node->next = NULL;

    Node *prev = NULL;
    Node *current = list->head;

    while (current != NULL &&
           compare_students(
               &current->student,
               &student
           ) <= 0) {

        prev = current;
        current = current->next;
    }

    new_node->next = current;

    if (prev == NULL) {
        list->head = new_node;
    } else {
        prev->next = new_node;
    }

    list->count++;

    return 0;
}


size_t list_remove(
    LinkedList *list,
    unsigned int id
) {
    if (list == NULL) {
        return 0;
    }

    Node *prev = NULL;
    Node *current = list->head;

    size_t removed = 0;

    while (current != NULL) {
        if (current->student.id == id) {

            Node *next = current->next;
            allocator_block memory = current;

            if (allocator_free(
                list->manager,
                &memory
            ) != 0) {
                break;
            }

            if (prev == NULL) {
                list->head = next;
            } else {
                prev->next = next;
            }

            current = next;

            list->count--;
            removed++;

        } else {
            prev = current;
            current = current->next;
        }
    }

    return removed;
}




void list_print(const LinkedList *list) {
    if (list == NULL) {
        return;
    }

    const Node *current = list->head;

    printf("\n            STUDENTS \n");
    printf("Count: %zu\n\n", list->count);

    printf("%-8s %-12s %-17s %-6s\n",
           "ID", "NAME", "SURNAME", "GROUP");

    while (current != NULL) {
        printf("%-8u %-12s %-17s %-6u\n",
               current->student.id,
               current->student.name,
               current->student.surname,
               current->student.group);

        current = current->next;
    }

    printf("\n");
}


// Освобождение списка

void list_deinit(LinkedList *list) {
    if (list == NULL) {
        return;
    }

    while (list->head != NULL) {
        Node *next = list->head->next;
        allocator_block memory = list->head;

        if (allocator_free(
            list->manager,
            &memory
        ) != 0) {
            return;
        }

        list->head = next;
        list->count--;
    }

    list->manager = NULL;
}