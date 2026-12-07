#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>

typedef enum allocator_fit_mode {
    ALLOCATOR_FIT_MODE_FIRST,
    ALLOCATOR_FIT_MODE_BEST,
    ALLOCATOR_FIT_MODE_WORST
} allocator_fit_mode;

typedef void *(*allocate_implementation)(
    void *buffer, size_t block_size
);

typedef void (*deallocate_implementation)(
    void *buffer, void *to_deallocate
);

typedef enum allocator_block_state {
    ALLOCATOR_BLOCK_STATE_ANCILLARY,
    ALLOCATOR_BLOCK_STATE_OCCUPIED
} allocator_block_state;

typedef void *allocator_context;
typedef void *allocator_block;
typedef struct Block {
    size_t size;
    struct Block *next;
    allocator_context owner;
} Block;

typedef struct Allocator {
    allocator_context parent;

    allocate_implementation allocate;
    deallocate_implementation deallocate;

    size_t available_size;
    allocator_fit_mode fit_mode;

    Block *head;
} Allocator;

int allocator_init(
    allocator_context init_context,
    allocator_context *to_init,
    allocate_implementation allocate,
    deallocate_implementation deallocate,
    size_t available_space_size,
    allocator_fit_mode initial_fit_mode
);

#endif