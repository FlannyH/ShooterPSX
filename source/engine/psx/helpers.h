#ifndef PSX_HELPERS_H
#define PSX_HELPERS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "hardware/gpu.h"
#include "hardware/gte.h"

#define NOP() __asm__ volatile("");

inline static uint32_t as_u32(const void* value) {
    return *(uint32_t*)value;
}

inline static void reset_gpu(void) {
    GPU_GP1 = as_u32(&(gpu_cmd_gp1_reset_gpu_t) {
        .gp1_type = GPU_CMD_GP1_RESET_GPU
    });
}

inline static void reset_gte(int res_x, int res_y, int ot_bucket_count) {
    uint32_t cop0_status;
    COP0_GET_IMM(COP0_STATUS, cop0_status);
    COP0_SET_IMM(COP0_STATUS, cop0_status | COP0_STATUS_CU2);
    GTE_CTRL_SET_IMM(GTE_CTRL_OFX, (res_x << 16) / 2);           // set offset x to center of the screen
    GTE_CTRL_SET_IMM(GTE_CTRL_OFY, (res_y << 16) / 2);           // set offset y to center of screen
    GTE_CTRL_SET_IMM(GTE_CTRL_H, ((res_x / 2) * 14281) / 10000); // fov = ~70 degrees (hardcoded)
    GTE_CTRL_SET_IMM(GTE_CTRL_ZSF3, ot_bucket_count / 3);
    GTE_CTRL_SET_IMM(GTE_CTRL_ZSF4, ot_bucket_count / 4);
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
