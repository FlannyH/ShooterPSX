#ifdef _PSX
#include "../common.h"
#include "../file.h"
#include "../memory.h"
#include "hardware/kernel_break.h"

#include <string.h>
#include <stdio.h>

int pc_file_size(int file_handle) {
    const int end = pc_lseek(file_handle, 0, PC_SEEK_END);
    const int start = pc_lseek(file_handle, 0, PC_SEEK_START);
    return end - start;
}

void file_init(const char* path) {
    (void)path;
    pc_init();
    // todo(pcdrv_stop_cd): desc: pdcrive stop cd spinning to spare the motor
}

int file_read(const char* path, uint32_t** destination, size_t* size, int on_stack, stack_t stack) {
    // Open file
    int file_handle = pc_open(path, PC_MODE_READ_ONLY);
    if (file_handle < 0) {
        printf("[ERROR] Error loading file \"%s\" via pcdrv!\n");
        return 0;
    }

    // Get file size and seek to start
    int end = pc_lseek(file_handle, 0, PC_SEEK_END);
    int start = pc_lseek(file_handle, 0, PC_SEEK_START);
    int data_size = (end - start);

    // Allocate space and read data
    if (on_stack) *destination = mem_stack_alloc(data_size, stack);
    else *destination = mem_dynamic_alloc(data_size, MEM_CAT_FILE, path);

    // Read :D
    pc_read(file_handle, data_size, *destination);
    *size = data_size;

    pc_close(file_handle);

    return 1;
}

#endif
