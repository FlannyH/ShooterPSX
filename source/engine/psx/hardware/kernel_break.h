#ifndef KERNEL_BREAK_H
#define KERNEL_BREAK_H

#ifdef __cplusplus
extern "C" {
#endif


// PCDRV functionality
typedef enum {
    PC_SEEK_START = 0,
    PC_SEEK_CURR = 1,
    PC_SEEK_END = 2,
} pc_seek_mode_t;

typedef enum {
   PC_MODE_READ_ONLY = 0,
   PC_MODE_WRITE_ONLY = 1,
   PC_MODE_READ_WRITE = 2,
} pc_open_mode_t;

void pc_init() {
    printf("file init\n");
    __asm__ volatile("break 0, 0x101");
}

int pc_open(const char* filename, int access_mode) {
    register const char* r_fn __asm__("a1") = filename;
    register int r_am __asm__("a2")         = access_mode;
    register int status __asm__("v0");
    register int info __asm__("v1");

    __asm__ volatile("break 0, 0x103" : "=r"(status), "=r"(info) : "r"(r_fn), "r"(r_am) : "memory");

    return status < 0 ? -info : info;
}

int pc_close(int file_handle) {
    register int r_fn __asm__("a1") = file_handle;
    register int status __asm__("v0");
    register int info __asm__("v1");

    __asm__ volatile("break 0, 0x104" : "=r"(status), "=r"(info) : "r"(r_fn) : "memory");

    return status < 0 ? -info : info;
}

int pc_read(int file_handle, int length, void* destination) {
    register int r_fn __asm__("a1")   = file_handle;
    register int r_len __asm__("a2")  = length;
    register void* r_dest __asm__("a3") = destination;
    register int status __asm__("v0");
    register int info __asm__("v1");

    __asm__ volatile("break 0, 0x105" : "=r"(status), "=r"(info) : "r"(r_fn), "r"(r_len), "r"(r_dest) : "memory");

    return status < 0 ? -info : info;
}

int pc_lseek(int file_handle, int offset, int seek_mode) {
    register int r_fn __asm__("a1")   = file_handle;
    register int r_off __asm__("a2")  = offset;
    register int r_mode __asm__("a3") = seek_mode;
    register int status __asm__("v0");
    register int info __asm__("v1");

    __asm__ volatile("break 0, 0x107" : "=r"(status), "=r"(info) : "r"(r_fn), "r"(r_off), "r"(r_mode) : "memory");

    return status < 0 ? -info : info;
}

#ifdef __cplusplus
}
#endif

#endif
