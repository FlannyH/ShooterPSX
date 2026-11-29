#ifndef KERNEL_B_H
#define KERNEL_B_H

#ifdef __cplusplus
extern "C" {
#endif

static inline uint32_t kernel_bcall(uint32_t function, uint32_t arg0, uint32_t arg1, uint32_t arg2, uint32_t arg3) {
    register uint32_t r_fn  __asm__("t1") = function;
    register uint32_t r_a0  __asm__("a0") = arg0;
    register uint32_t r_a1  __asm__("a1") = arg1;
    register uint32_t r_a2  __asm__("a2") = arg2;
    register uint32_t r_a3  __asm__("a3") = arg3;
    register uint32_t r_v0  __asm__("v0");

    __asm__ volatile (
        ".set push\n"
		".set noreorder\n"
        "jal   0xB0\n\t"
        "addiu $sp, $sp, -16\n"
        "addiu $sp, $sp, 16\n"
        ".set pop\n"
        : "=r"(r_v0), "+r"(r_fn), "+r"(r_a0), "+r"(r_a1), "+r"(r_a2), "+r"(r_a3)
        :
        : "v1", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "ra", "hi", "lo", "memory"
    );

    return r_v0;
}

static inline int kernel_open_event(uint32_t class, uint32_t spec, uint32_t mode, void (*callback)(void)) {
    return (int)kernel_bcall(0x08, class, spec, mode, (uint32_t)(uintptr_t)callback);
}

static inline int kernel_wait_event(int event) {
    return (int)kernel_bcall(0x0A, (uint32_t)event, 0, 0, 0);
}

static inline int kernel_enable_event(int event) {
    return (int)kernel_bcall(0x0C, (uint32_t)event, 0, 0, 0);
}

#ifdef __cplusplus
}
#endif

#endif
