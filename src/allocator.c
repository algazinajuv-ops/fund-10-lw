#include "allocator.h"
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>

#define ALIGNMENT _Alignof(max_align_t)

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


static size_t align_up(size_t size, size_t alignment) {
    size_t remain = size % alignment;

    if (remain == 0) {
        return size;
    }

    return size + (alignment - remain);
}

static size_t get_allocator_header_size(void) {
    return align_up(sizeof(Allocator), ALIGNMENT);
}

static size_t get_block_header_size(void) {
    return align_up(sizeof(Block), ALIGNMENT);
}

static unsigned char *get_memory_start(Allocator *manager) {
    return (unsigned char *)manager
           + get_allocator_header_size();
}

static unsigned char *get_memory_end(Allocator *manager) {
    return get_memory_start(manager)
           + manager->available_size;
}

static unsigned char *get_block_data(Block *block) {
    return (unsigned char *)block
           + get_block_header_size();
}

static unsigned char *get_block_end(Block *block) {
    return get_block_data(block)
           + align_up(block->size, ALIGNMENT);
}

static int is_valid_mode(allocator_fit_mode mode) {
    return mode == ALLOCATOR_FIT_MODE_FIRST ||
           mode == ALLOCATOR_FIT_MODE_BEST ||
           mode == ALLOCATOR_FIT_MODE_WORST;
}


int allocator_init(
    allocator_context init_context,
    allocator_context *to_init,
    allocate_implementation allocate,
    deallocate_implementation deallocate,
    size_t available_space_size,
    allocator_fit_mode initial_fit_mode
) {
    if (to_init == NULL) {
        return -1;
    }

    if (init_context != NULL &&
        (allocate == NULL || deallocate == NULL)) {
        return -1;
    }

    if (available_space_size == 0) {
        return -1;
    }

    if (!is_valid_mode(initial_fit_mode)) {
        return -1;
    }

    size_t header_size = get_allocator_header_size();

    if (available_space_size > SIZE_MAX - header_size) {
        return -1;
    }

    size_t total_size = header_size + available_space_size;

    Allocator *manager;

    if (init_context == NULL) {
        manager = malloc(total_size);
    } else {
        manager = allocate(init_context, total_size);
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


int allocator_deinit(allocator_context *to_deinit) {
    if (to_deinit == NULL || *to_deinit == NULL) {
        return -1;
    }

    Allocator *manager = *to_deinit;

    if (manager->parent == NULL) {
        free(manager);
    } else {
        manager->deallocate(manager->parent, manager);
    }

    *to_deinit = NULL;

    return 0;
}



int allocator_malloc(
    allocator_context context,
    size_t block_size,
    allocator_block *result_target
) {
    if (context == NULL ||
        result_target == NULL ||
        block_size == 0) {
        return -1;
    }

    Allocator *manager = context;

    size_t header_size = get_block_header_size();

    if (block_size > SIZE_MAX - (ALIGNMENT - 1)) {
        return -1;
    }

    size_t data_size = align_up(block_size, ALIGNMENT);

    if (data_size > SIZE_MAX - header_size) {
        return -1;
    }

    size_t required_size = header_size + data_size;

    unsigned char *memory_end = get_memory_end(manager);
    unsigned char *gap_start = get_memory_start(manager);

    Block *prev = NULL;
    Block *current = manager->head;

    unsigned char *selected = NULL;
    Block *selected_prev = NULL;
    Block *selected_next = NULL;

    size_t selected_size = 0;

    while (1) {
        unsigned char *gap_end;

        if (current != NULL) {
            gap_end = (unsigned char *)current;
        } else {
            gap_end = memory_end;
        }

        size_t gap_size = (size_t)(gap_end - gap_start);

        if (gap_size >= required_size) {
            int choose = 0;

            if (selected == NULL) {
                choose = 1;
            } else if (
                manager->fit_mode == ALLOCATOR_FIT_MODE_BEST &&
                gap_size < selected_size
            ) {
                choose = 1;
            } else if (
                manager->fit_mode == ALLOCATOR_FIT_MODE_WORST &&
                gap_size > selected_size
            ) {
                choose = 1;
            }

            if (choose) {
                selected = gap_start;
                selected_size = gap_size;
                selected_prev = prev;
                selected_next = current;
            }

            if (manager->fit_mode ==
                ALLOCATOR_FIT_MODE_FIRST) {
                break;
            }
        }

        if (current == NULL) {
            break;
        }

        gap_start = get_block_end(current);

        prev = current;
        current = current->next;
    }


    if (selected == NULL) {
        return -1;
    }


    Block *new_block = (Block *)selected;

    new_block->size = block_size;
    new_block->owner = manager;
    new_block->next = selected_next;


    if (selected_prev == NULL) {
        manager->head = new_block;
    } else {
        selected_prev->next = new_block;
    }


    *result_target = get_block_data(new_block);

    return 0;
}




int allocator_free(
    allocator_context context,
    allocator_block *to_deallocate
) {
    if (context == NULL ||
        to_deallocate == NULL ||
        *to_deallocate == NULL) {
        return -1;
    }

    Allocator *manager = context;

    Block *prev = NULL;
    Block *current = manager->head;


    while (current != NULL) {
        if (get_block_data(current) == *to_deallocate) {
            break;
        }

        prev = current;
        current = current->next;
    }


    if (current == NULL) {
        return -1;
    }

    if (current->owner != manager) {
        return -1;
    }


    if (prev == NULL) {
        manager->head = current->next;
    } else {
        prev->next = current->next;
    }

    *to_deallocate = NULL;

    return 0;
}



int allocator_set_fit_mode(
    allocator_context target,
    allocator_fit_mode to_set
) {
    if (target == NULL || !is_valid_mode(to_set)) {
        return -1;
    }

    Allocator *manager = target;

    manager->fit_mode = to_set;

    return 0;
}



int allocator_dump(
    allocator_context const custom_manager,
    void (*block_dump_callback)(
        allocator_context const custom_manager,
        void const *block_local_address_shift,
        size_t block_size,
        allocator_block_state block_state
    )
) {
    if (custom_manager == NULL ||
        block_dump_callback == NULL) {
        return -1;
    }

    Allocator *manager = custom_manager;

    unsigned char *start = get_memory_start(manager);
    unsigned char *end = get_memory_end(manager);
    unsigned char *cursor = start;

    Block *current = manager->head;

    while (current != NULL) {
        unsigned char *block_start =
            (unsigned char *)current;


        if (block_start > cursor) {
            block_dump_callback(
                custom_manager,
                (void *)(uintptr_t)(cursor - start),
                (size_t)(block_start - cursor),
                ALLOCATOR_BLOCK_STATE_ANCILLARY
            );
        }

        block_dump_callback(
            custom_manager,
            (void *)(uintptr_t)(
                get_block_data(current) - start
            ),
            current->size,
            ALLOCATOR_BLOCK_STATE_OCCUPIED
        );

        cursor = get_block_end(current);
        current = current->next;
    }

    if (cursor < end) {
        block_dump_callback(
            custom_manager,
            (void *)(uintptr_t)(cursor - start),
            (size_t)(end - cursor),
            ALLOCATOR_BLOCK_STATE_ANCILLARY
        );
    }

    return 0;
}




static const char *get_mode_name(allocator_fit_mode mode) {
    switch (mode) {
        case ALLOCATOR_FIT_MODE_FIRST:
            return "FIRST FIT";

        case ALLOCATOR_FIT_MODE_BEST:
            return "BEST FIT";

        case ALLOCATOR_FIT_MODE_WORST:
            return "WORST FIT";

        default:
            return "UNKNOWN";
    }
}

void allocator_print_memory(allocator_context context) {
    if (context == NULL) {
        printf("Allocator does not exist\n");
        return;
    }

    Allocator *manager = context;

    unsigned char *start = get_memory_start(manager);
    unsigned char *end = get_memory_end(manager);
    unsigned char *cursor = start;

    Block *current = manager->head;

    size_t free_size = 0;
    size_t occupied_size = 0;
    size_t metadata_size = 0;
    size_t padding_size = 0;
    size_t largest_gap = 0;
    size_t count = 0;

    printf("\n           MEMORY MAP           \n");
    printf("Mode: %s\n", get_mode_name(manager->fit_mode));
    printf("Capacity: %zu bytes\n", manager->available_size);
    printf("Alignment: %zu bytes\n", (size_t)ALIGNMENT);
    printf("Manager header: %zu bytes\n",
           get_allocator_header_size());

    printf("\n");
    printf("%-10s %-10s %-10s\n",
           "OFFSET", "SIZE", "STATE");
    printf("\n");

    while (current != NULL) {
        unsigned char *block_start =
            (unsigned char *)current;

        size_t gap = (size_t)(block_start - cursor);

        if (gap > 0) {
            printf("%-10zu %-10zu FREE\n",
                   (size_t)(cursor - start), gap);

            free_size += gap;

            if (gap > largest_gap) {
                largest_gap = gap;
            }
        }

        size_t header = get_block_header_size();

        printf("%-10zu %-10zu HEADER\n",
               (size_t)(block_start - start), header);

        printf("%-10zu %-10zu OCCUPIED #%zu\n",
               (size_t)(get_block_data(current) - start),
               current->size,
               count + 1);

        size_t padding =
            align_up(current->size, ALIGNMENT)
            - current->size;

        if (padding > 0) {
            printf("%-10zu %-10zu PADDING\n",
                   (size_t)(
                       get_block_data(current)
                       + current->size - start
                   ),
                   padding);
        }

        occupied_size += current->size;
        metadata_size += header;
        padding_size += padding;

        count++;

        cursor = get_block_end(current);
        current = current->next;
    }

    if (cursor < end) {
        size_t gap = (size_t)(end - cursor);

        printf("%-10zu %-10zu FREE\n",
               (size_t)(cursor - start), gap);

        free_size += gap;

        if (gap > largest_gap) {
            largest_gap = gap;
        }
    }

    printf("\n");
    printf("Allocated blocks: %zu\n", count);
    printf("User data:        %zu B\n", occupied_size);
    printf("Block headers:    %zu B\n", metadata_size);
    printf("Padding:          %zu B\n", padding_size);
    printf("Free memory:      %zu B\n", free_size);
    printf("Largest gap:      %zu B\n", largest_gap);

    printf("Accounting:       %zu / %zu B\n",
           occupied_size + metadata_size +
           padding_size + free_size,
           manager->available_size);

    printf("\n");
}
