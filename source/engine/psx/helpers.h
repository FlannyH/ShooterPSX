#ifndef PSX_HELPERS_H
#define PSX_HELPERS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "hardware/gpu.h"

#define NOP() __asm__ volatile("");

inline static uint32_t as_u32(const void* value) {
    return *(uint32_t*)value;
}

inline static void reset_gpu(void) {
    GPU_GP1 = as_u32(&(gpu_cmd_gp1_reset_gpu_t) {
        .gp1_type = GPU_CMD_GP1_RESET_GPU
    });
}

inline static void micro_delay() { // todo(irq_handler): desc: implement actual interrupt handler
    for (int i = 0; i < 1000; ++i) NOP();
}

inline static void wait_for_gp0_ready(void) {
    while (!(GPU_STAT->ready_for_command)) NOP();
}

void set_video_output(int16_t new_res_x, int16_t new_res_y, int set_pal);

#ifdef __cplusplus
}
#endif

#endif
