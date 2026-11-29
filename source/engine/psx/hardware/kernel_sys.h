#ifndef KERNEL_SYS_H
#define KERNEL_SYS_H

#ifdef __cplusplus
extern "C" {
#endif

static inline int kernel_syscall(int function) {
    register int r_a0 __asm__("a0") = function;
    register int r_v0 __asm__("v0");
    __asm__ volatile (
        "syscall"
        : "=r"(r_v0), "+r"(r_a0)
        :
        : "memory"
    );
    return (int)r_v0;
}

static inline int kernel_enter_critical_section(void) {
    return kernel_syscall(0x01);
}

static inline int kernel_exit_critical_section(void) {
    return kernel_syscall(0x02);
}

#ifdef __cplusplus
}
#endif

#endif
