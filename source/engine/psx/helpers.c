#include "helpers.h"
#include <stdio.h>

void set_video_output(int16_t new_res_x, int16_t new_res_y, int set_pal) {
    // Set video output mode based on resolution
    gpu_cmd_gp1_display_mode_t display_mode_params = {
        .is_pal            = set_pal,
        .flip_horizontally = 0,
        .gp1_type          = GPU_CMD_GP1_DISPLAY_MODE,
    };

    const int32_t center_x = 0x760;                 // i love magic numbers
    const int32_t center_y = set_pal ? 0xa3 : 0x88; // i love magic numbers
    int32_t offset_x       = 0;
    int32_t offset_y       = 0;

    if (new_res_x <= 256) {
        display_mode_params.res_x1 = 0;
        display_mode_params.res_x2 = 0;
        offset_x                   = (new_res_x * 10) / 2;
    } else if (new_res_x <= 320) {
        display_mode_params.res_x1 = 1;
        display_mode_params.res_x2 = 0;
        offset_x                   = (new_res_x * 8) / 2;
    } else if (new_res_x <= 368) {
        display_mode_params.res_x1 = 0;
        display_mode_params.res_x2 = 1;
        offset_x                   = (new_res_x * 7) / 2;
    } else if (new_res_x <= 512) {
        display_mode_params.res_x1 = 2;
        display_mode_params.res_x2 = 0;
        offset_x                   = (new_res_x * 5) / 2;
    } else if (new_res_x <= 640) {
        display_mode_params.res_x1 = 3;
        display_mode_params.res_x2 = 0;
        offset_x                   = (new_res_x * 4) / 2;
    } else {
        printf("Invalid new_res_x %i - new_res_x must be 640 or lower", new_res_x);
    }

    if ((set_pal && new_res_y <= 288) || (!set_pal && new_res_y <= 240)) {
        display_mode_params.interlaced = 0;
        display_mode_params.res_y      = 0;
        offset_y                       = new_res_y / 2;
    } else if ((set_pal && new_res_y <= 576) || (!set_pal && new_res_y <= 480)) {
        display_mode_params.interlaced = 1;
        display_mode_params.res_y      = 1;
        offset_y                       = new_res_y / 4;
    } else {
        printf("invalid res_y %i - res_y must be 576 or lower for PAL, and 480 or lower for NTSC\n", new_res_y);
    }

    GPU_GP1 = as_u32(&(gpu_cmd_gp1_display_range_x_t) {
        .x1       = center_x - offset_x,
        .x2       = center_x + offset_x,
        .gp1_type = GPU_CMD_GP1_DISPLAY_RANGE_X,
    });

    GPU_GP1 = as_u32(&(gpu_cmd_gp1_display_range_y_t) {
        .y1       = center_y - offset_y,
        .y2       = center_y + offset_y,
        .gp1_type = GPU_CMD_GP1_DISPLAY_RANGE_Y,
    });

    GPU_GP1 = as_u32(&(gpu_cmd_gp1_display_area_start_t) {
        .x        = 0,
        .y        = 0,
        .gp1_type = GPU_CMD_GP1_DISPLAY_AREA_START,
    });

    GPU_GP1 = as_u32(&display_mode_params);

    wait_for_gp0_ready();

    GPU_GP1 = as_u32(&(gpu_cmd_gp0_tex_page_t) {
        .tex_page =
            {
                .enable_dither          = 1,
                .draw_to_display_buffer = 0,
            },
        .attribute_type = CMD_ATTRIBUTE_TEX_PAGE,
        .gp0_type       = GPU_CMD_GP0_ENV,
    });
}
