#include "allocator.h"
#include <stdlib.h>
#include <stdint.h>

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
){
    if (to_init == NULL){return -1;}
    if (init_context != NULL) {
    if (allocate == NULL || deallocate == NULL) {return -1;}
    }
    if (available_space_size == 0){return -1;}
    if (initial_fit_mode!= ALLOCATOR_FIT_MODE_FIRST && initial_fit_mode!= ALLOCATOR_FIT_MODE_BEST && initial_fit_mode!= ALLOCATOR_FIT_MODE_WORST){return -1;}
    Allocator *manager;
    if (available_space_size > SIZE_MAX - sizeof(Allocator)) {
    return -1;
    }
    if (init_context == NULL) {
        manager = malloc(sizeof(Allocator)+ available_space_size);
    } else {
        manager = allocate(init_context, sizeof(Allocator)+ available_space_size);
    }

    if (manager == NULL) {
        return -1;
    }
    manager->parent = init_context;
    manager->allocate = allocate;
    manager->deallocate = deallocate;
    manager->available_size = available_space_size;
    manager->fit_mode = initial_fit_mode;
    manager->head = NULL;
    *to_init = manager;

    return 0;
}


int allocator_deinit(allocator_context *to_deinit){
    if (to_deinit == NULL || *to_deinit==NULL){return -1;}

    Allocator *manager = *to_deinit;
    if (manager->parent ==NULL){
        free(manager);
    } else{
        manager -> deallocate(manager->parent, manager);
    }
    to_deinit = NULL;
    return 0;
}

static unsigned char *get_memory_start(Allocator *manager) {
    return (unsigned char *)(manager + 1);
}

static unsigned char *get_memory_end(Allocator *manager) {
    return manager -> available_size+ get_memory_start(manager);
}

static size_t align_up(size_t size, size_t alignment) {
    size_t remain = size % alignment;
    if (remain == 0 ){
        return size;
    } else {
        return size+(alignment-remain);
    }

}

static size_t get_allocator_header_size(void) {
    return align_up(sizeof(Allocator), _Alignof(max_align_t));
}

static size_t get_block_header_size(void) {
    return align_up(sizeof(Block), _Alignof(max_align_t));
}