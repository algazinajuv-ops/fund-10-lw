#include "allocator.h"
#include "list.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#define MAX_BLOCKS 100
 
static int parse_mode(
    const char *str,
    allocator_fit_mode *mode
) {
    if (strcmp(str, "first") == 0) {
        *mode = ALLOCATOR_FIT_MODE_FIRST;
    } else if (strcmp(str, "best") == 0) {
        *mode = ALLOCATOR_FIT_MODE_BEST;
    } else if (strcmp(str, "worst") == 0) {
        *mode = ALLOCATOR_FIT_MODE_WORST;
    } else {
        return -1;
    }

    return 0;
}
 
static int parse_size(const char *str, size_t *size) {
    char *end;

    if (*str < '0' || *str > '9') {
        return -1;
    }

    errno = 0;
    unsigned long long value = strtoull(str, &end, 10);

    if (errno == ERANGE || *end != '\0' ||
        value == 0 || value > SIZE_MAX) {
        return -1;
    }

    *size = (size_t)value;

    return 0;
}
 
static void print_block(
    allocator_context const manager,
    void const *address,
    size_t size,
    allocator_block_state state
) {
    (void)manager;

    printf("[0x%zx|%zu] %s\n",
           (size_t)(uintptr_t)address,
           size,
           state == ALLOCATOR_BLOCK_STATE_OCCUPIED
               ? "occupied"
               : "free");
}
 
static int process_file(
    LinkedList *list,
    const char *filename
) {
    FILE *file = fopen(filename, "r");

    if (file == NULL) {
        printf("cannot open file: %s\n", filename);
        return -1;
    }

    char command[256];

    while (fgets(command, sizeof(command), file)) {
        Student student;
        unsigned int id;

        if (sscanf(
            command,
            "add %u %10s %15s %u",
            &student.id,
            student.name,
            student.surname,
            &student.group
        ) == 4) {

            if (list_add(list, student) != 0) {
                printf("cannot add student %u\n",
                       student.id);
                fclose(file);
                return -1;
            }

        } else if (
            sscanf(command, "remove %u", &id) == 1
        ) {
            list_remove(list, id);
        }
    }

    int result = ferror(file) ? -1 : 0;

    fclose(file);

    return result;
}
 
static int run_demo(
    allocator_context manager,
    const char *filename
) {
    allocator_block text = NULL;
    allocator_block numbers = NULL;

    LinkedList list;

    int result = -1;

    if (list_init(&list, manager) != 0) {
        return -1;
    }

    if (allocator_malloc(
        manager,
        sizeof("it works!"),
        &text
    ) != 0) {
        printf("cannot allocate string\n");
        goto cleanup;
    }

    strcpy(text, "it works!");

    printf("%s\n", (char *)text);

    int primes[25] = {
        2, 3, 5, 7, 11,
        13, 17, 19, 23, 29,
        31, 37, 41, 43, 47,
        53, 59, 61, 67, 71,
        73, 79, 83, 89, 97
    };

    if (allocator_malloc(
        manager,
        25 * sizeof(int),
        &numbers
    ) != 0) {
        printf("cannot allocate array\n");
        goto cleanup;
    }

    memcpy(numbers, primes, sizeof(primes));

    int *array = numbers;

    printf("prime numbers:\n");

    for (int i = 0; i < 25; i++) {
        printf("%d ", array[i]);
    }

    printf("\n");

    if (process_file(&list, filename) != 0) {
        goto cleanup;
    }

    list_print(&list);

    printf("\nrequired allocator dump:\n");

    allocator_dump(manager, print_block);

    allocator_print_memory(manager);

    result = 0;

cleanup:

    list_deinit(&list);

    if (text != NULL) {
        allocator_free(manager, &text);
    }

    if (numbers != NULL) {
        allocator_free(manager, &numbers);
    }

    printf("\nmemory after cleanup:\n");

    allocator_print_memory(manager);

    return result;
}
 
static void print_menu(void) {
    printf("\n         allocator cli \n");
    printf("1. allocate memory\n");
    printf("2. free memory\n");
    printf("3. change fit mode\n");
    printf("4. show memory map\n");
    printf("5. show allocated blocks\n");
    printf("0. exit\n");
    printf("\n");
    printf("command: ");
}
 
static void run_cli(allocator_context manager) {
    allocator_block blocks[MAX_BLOCKS] = {NULL};
    size_t sizes[MAX_BLOCKS] = {0};

    char line[128];
    int running = 1;

    allocator_print_memory(manager);

    while (running) {
        int command;

        print_menu();

        if (!fgets(line, sizeof(line), stdin)) {
            break;
        }

        if (sscanf(line, "%d", &command) != 1) {
            printf("invalid command\n");
            continue;
        }

        switch (command) {

            case 1: {
                size_t size;

                printf("block size: ");

                if (!fgets(line, sizeof(line), stdin)) {
                    running = 0;
                    break;
                }

                line[strcspn(line, "\r\n")] = '\0';

                if (parse_size(line, &size) != 0) {
                    printf("invalid size\n");
                    break;
                }

                int index = -1;

                for (int i = 0; i < MAX_BLOCKS; i++) {
                    if (blocks[i] == NULL) {
                        index = i;
                        break;
                    }
                }

                if (index == -1) {
                    printf("block limit reached\n");
                    break;
                }

                if (allocator_malloc(
                    manager,
                    size,
                    &blocks[index]
                ) == 0) {
                    sizes[index] = size;

                    printf("allocated block id: %d\n",
                           index);
                } else {
                    printf("allocation failed\n");
                }

                allocator_print_memory(manager);

                break;
            }

            case 2: {
                int id;

                printf("block id: ");

                if (!fgets(line, sizeof(line), stdin)) {
                    running = 0;
                    break;
                }

                if (sscanf(line, "%d", &id) != 1 ||
                    id < 0 ||
                    id >= MAX_BLOCKS ||
                    blocks[id] == NULL) {

                    printf("invalid block id\n");
                    break;
                }

                if (allocator_free(
                    manager,
                    &blocks[id]
                ) == 0) {
                    sizes[id] = 0;

                    printf("block %d freed\n", id);
                } else {
                    printf("deallocation failed\n");
                }

                allocator_print_memory(manager);

                break;
            }

            case 3: {
                int mode;

                printf("0. first fit\n");
                printf("1. best fit\n");
                printf("2. worst fit\n");
                printf("mode: ");

                if (!fgets(line, sizeof(line), stdin)) {
                    running = 0;
                    break;
                }

                if (sscanf(line, "%d", &mode) != 1 ||
                    mode < 0 || mode > 2) {

                    printf("invalid mode\n");
                    break;
                }

                allocator_set_fit_mode(
                    manager,
                    (allocator_fit_mode)mode
                );

                allocator_print_memory(manager);

                break;
            }

            case 4:
                allocator_print_memory(manager);
                break;

            case 5:
                printf("\n%-8s %-12s %-20s\n",
                       "id", "size", "address");

                for (int i = 0; i < MAX_BLOCKS; i++) {
                    if (blocks[i] != NULL) {
                        printf("%-8d %-12zu %p\n",
                               i,
                               sizes[i],
                               blocks[i]);
                    }
                }

                break;

            case 0:
                running = 0;
                break;

            default:
                printf("unknown command\n");
        }
    }

    for (int i = 0; i < MAX_BLOCKS; i++) {
        if (blocks[i] != NULL) {
            allocator_free(manager, &blocks[i]);
        }
    }

    printf("\nmemory after cleanup:\n");

    allocator_print_memory(manager);
}
 
int main(int argc, char *argv[]) {

    if (argc != 4) {
        printf("usage:\n");
        printf("%s <size> <mode> <file>\n", argv[0]);
        printf("%s <size> <mode> --cli\n", argv[0]);
        printf("modes: first, best, worst\n");

        return 1;
    }

    size_t memory_size;

    if (parse_size(argv[1], &memory_size) != 0) {
        printf("invalid memory size\n");
        return 1;
    }

    allocator_fit_mode mode;

    if (parse_mode(argv[2], &mode) != 0) {
        printf("invalid fit mode\n");
        return 1;
    }

    allocator_context manager = NULL;

    if (allocator_init(
        NULL,
        &manager,
        NULL,
        NULL,
        memory_size,
        mode
    ) != 0) {
        printf("allocator initialization failed\n");
        return 1;
    }

    int result = 0;

    if (strcmp(argv[3], "--cli") == 0) {
        run_cli(manager);
    } else {
        result = run_demo(manager, argv[3]);
    }

    allocator_deinit(&manager);

    return result == 0 ? 0 : 1;
}
