#include "allocator.h"
#include "list.h"
#include <stdio.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>

static void test_init(void) {
    allocator_context manager = NULL;

    assert(allocator_init(NULL, &manager, NULL, NULL,
        1024, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(manager != NULL);
    assert(allocator_deinit(&manager) == 0);
    assert(manager == NULL);

    puts("test_init: ok");
}

static void test_malloc_free(void) {
    allocator_context manager = NULL;
    allocator_block block = NULL;

    assert(allocator_init(NULL, &manager, NULL, NULL,
        1024, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_malloc(manager, 100, &block) == 0);
    assert(block != NULL);

    memset(block, 42, 100);

    unsigned char *data = block;

    for (int i = 0; i < 100; i++) {
        assert(data[i] == 42);
    }

    assert(allocator_free(manager, &block) == 0);
    assert(block == NULL);

    allocator_deinit(&manager);

    puts("test_malloc_free: ok");
}

static void test_alignment(void) {
    allocator_context manager = NULL;
    allocator_block blocks[20] = {NULL};

    assert(allocator_init(NULL, &manager, NULL, NULL,
        4096, ALLOCATOR_FIT_MODE_FIRST) == 0);

    for (int i = 0; i < 20; i++) {
        assert(allocator_malloc(manager, i + 1,
            &blocks[i]) == 0);

        assert((uintptr_t)blocks[i] %
            _Alignof(max_align_t) == 0);
    }

    for (int i = 0; i < 20; i++) {
        assert(allocator_free(manager, &blocks[i]) == 0);
    }

    allocator_deinit(&manager);

    puts("test_alignment: ok");
}

static void test_invalid_arguments(void) {
    allocator_context manager = NULL;
    allocator_block block = NULL;

    assert(allocator_init(NULL, NULL, NULL, NULL,
        1024, ALLOCATOR_FIT_MODE_FIRST) != 0);

    assert(allocator_init(NULL, &manager, NULL, NULL,
        0, ALLOCATOR_FIT_MODE_FIRST) != 0);

    assert(allocator_init(NULL, &manager, NULL, NULL,
        SIZE_MAX, ALLOCATOR_FIT_MODE_FIRST) != 0);

    assert(allocator_init(NULL, &manager, NULL, NULL,
        1024, (allocator_fit_mode)99) != 0);

    assert(allocator_malloc(NULL, 10, &block) != 0);
    assert(allocator_deinit(&manager) != 0);

    assert(allocator_init(NULL, &manager, NULL, NULL,
        1024, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_malloc(manager, 0, &block) != 0);
    assert(allocator_malloc(manager, 10, NULL) != 0);
    assert(allocator_malloc(manager, SIZE_MAX, &block) != 0);
    assert(allocator_free(manager, &block) != 0);

    assert(allocator_set_fit_mode(manager,
        (allocator_fit_mode)99) != 0);

    allocator_deinit(&manager);

    puts("test_invalid_arguments: ok");
}

static void test_out_of_memory(void) {
    allocator_context manager = NULL;
    allocator_block block = NULL;

    assert(allocator_init(NULL, &manager, NULL, NULL,
        128, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_malloc(manager, 256, &block) != 0);
    assert(block == NULL);

    allocator_deinit(&manager);

    puts("test_out_of_memory: ok");
}

static void test_wrong_owner(void) {
    allocator_context first = NULL;
    allocator_context second = NULL;
    allocator_block block = NULL;

    assert(allocator_init(NULL, &first, NULL, NULL,
        1024, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_init(NULL, &second, NULL, NULL,
        1024, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_malloc(first, 100, &block) == 0);

    assert(allocator_free(second, &block) != 0);
    assert(block != NULL);

    assert(allocator_free(first, &block) == 0);

    allocator_deinit(&first);
    allocator_deinit(&second);

    puts("test_wrong_owner: ok");
}

static void test_merge(void) {
    allocator_context manager = NULL;

    allocator_block a = NULL;
    allocator_block b = NULL;
    allocator_block c = NULL;
    allocator_block d = NULL;

    assert(allocator_init(NULL, &manager, NULL, NULL,
        1024, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_malloc(manager, 100, &a) == 0);
    assert(allocator_malloc(manager, 100, &b) == 0);
    assert(allocator_malloc(manager, 100, &c) == 0);
    assert(allocator_malloc(manager, 100, &d) == 0);

    uintptr_t address = (uintptr_t)b;

    assert(allocator_free(manager, &b) == 0);
    assert(allocator_free(manager, &d) == 0);
    assert(allocator_free(manager, &c) == 0);

    allocator_block result = NULL;

    assert(allocator_malloc(manager, 300, &result) == 0);
    assert((uintptr_t)result == address);

    allocator_free(manager, &a);
    allocator_free(manager, &result);
    allocator_deinit(&manager);

    puts("test_merge: ok");
}

static void test_fit_mode(allocator_fit_mode mode) {
    allocator_context manager = NULL;
    allocator_block blocks[6] = {NULL};
    allocator_block result = NULL;

    size_t sizes[6] = {240, 16, 96, 16, 400, 16};

    assert(allocator_init(NULL, &manager, NULL, NULL,
        4096, ALLOCATOR_FIT_MODE_FIRST) == 0);

    for (int i = 0; i < 6; i++) {
        assert(allocator_malloc(manager, sizes[i],
            &blocks[i]) == 0);
    }

    uintptr_t first = (uintptr_t)blocks[0];
    uintptr_t best = (uintptr_t)blocks[2];

    allocator_block tail = NULL;
    size_t tail_size = 4096;

    while (tail_size > 0) {
        if (allocator_malloc(manager, tail_size, &tail) == 0) {
            break;
        }
        tail_size--;
    }

    assert(tail != NULL);

    uintptr_t worst = (uintptr_t)blocks[4];

    assert(allocator_free(manager, &blocks[0]) == 0);
    assert(allocator_free(manager, &blocks[2]) == 0);
    assert(allocator_free(manager, &blocks[4]) == 0);

    assert(allocator_set_fit_mode(manager, mode) == 0);
    assert(allocator_malloc(manager, 64, &result) == 0);

    if (mode == ALLOCATOR_FIT_MODE_FIRST) {
        assert((uintptr_t)result == first);
        puts("test_first_fit: ok");
    } else if (mode == ALLOCATOR_FIT_MODE_BEST) {
        assert((uintptr_t)result == best);
        puts("test_best_fit: ok");
    } else {
        assert((uintptr_t)result == worst);
        puts("test_worst_fit: ok");
    }

    allocator_free(manager, &result);
    allocator_free(manager, &tail);

    for (int i = 0; i < 6; i++) {
        if (blocks[i] != NULL) {
            allocator_free(manager, &blocks[i]);
        }
    }

    allocator_deinit(&manager);
}

static void *parent_allocate(void *context, size_t size) {
    allocator_block block = NULL;

    if (allocator_malloc(context, size, &block) != 0) {
        return NULL;
    }

    return block;
}

static void parent_deallocate(void *context, void *memory) {
    allocator_block block = memory;
    assert(allocator_free(context, &block) == 0);
}

static void test_nested_allocator(void) {
    allocator_context parent = NULL;
    allocator_context child = NULL;
    allocator_block block = NULL;

    assert(allocator_init(NULL, &parent, NULL, NULL,
        4096, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_init(parent, &child,
        parent_allocate, parent_deallocate,
        1024, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(allocator_malloc(child, 100, &block) == 0);

    assert(allocator_free(parent, &block) != 0);
    assert(allocator_free(child, &block) == 0);

    assert(allocator_deinit(&child) == 0);
    assert(child == NULL);

    assert(allocator_malloc(parent, 3000, &block) == 0);
    allocator_free(parent, &block);

    allocator_deinit(&parent);

    puts("test_nested_allocator: ok");
}

static void test_list(void) {
    allocator_context manager = NULL;
    LinkedList list;

    assert(allocator_init(NULL, &manager, NULL, NULL,
        4096, ALLOCATOR_FIT_MODE_FIRST) == 0);

    assert(list_init(&list, manager) == 0);

    Student a = {1, "Ivan", "Ivanov", 105};
    Student b = {2, "Anna", "Petrova", 101};
    Student c = {3, "Maria", "Abramova", 101};
    Student d = {1, "Petr", "Sidorov", 102};

    assert(list_add(&list, a) == 0);
    assert(list_add(&list, b) == 0);
    assert(list_add(&list, c) == 0);
    assert(list_add(&list, d) == 0);

    assert(list.count == 4);

    Node *current = list.head;

    assert(current->student.id == 3);
    current = current->next;

    assert(current->student.id == 2);
    current = current->next;

    assert(current->student.id == 1);
    assert(current->student.group == 102);

    current = current->next;
    assert(current->student.group == 105);
    assert(current->next == NULL);

    assert(list_remove(&list, 1) == 2);
    assert(list.count == 2);
    assert(list_remove(&list, 99) == 0);

    list_deinit(&list);

    assert(list.head == NULL);
    assert(list.count == 0);

    allocator_deinit(&manager);

    puts("test_list: ok");
}

int main(void) {
    test_init();
    test_malloc_free();
    test_alignment();
    test_invalid_arguments();
    test_out_of_memory();
    test_wrong_owner();
    test_merge();

    test_fit_mode(ALLOCATOR_FIT_MODE_FIRST);
    test_fit_mode(ALLOCATOR_FIT_MODE_BEST);
    test_fit_mode(ALLOCATOR_FIT_MODE_WORST);

    test_nested_allocator();
    test_list();

    puts("\nall tests passed");

    return 0;
}
 