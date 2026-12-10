#include "../renderer.h"
#include "../texture.h"
#include "../texture_pool.h"
#include "renderer.h"
#include "helpers.h"
#include "hardware/dma.h"
#include "hardware/gpu.h"
#include "hardware/gpu_poly.h"
#include "hardware/gte.h"
#include "hardware/irq.h"
#include "hardware/timer.h"
#include "hardware/kernel_b.h"
#include "hardware/kernel_sys.h"
#include <psxgpu.h>

void *InterruptCallback(int irq, void (*func)(void)); // todo(irq_handling): desc: switch away from psn00b's irq handling

#if FRAC_BITS > 12
#define SCALAR_TO_F12(val) ((val) >> (FRAC_BITS - 12))
#else
#define SCALAR_TO_F12(val) ((val) << (12 - FRAC_BITS))
#endif

typedef struct {
    gpu_vertex_t top_left;
    gpu_vertex_t size;
    uint32_t pre_frame[4];
} framebuffer_t;

framebuffer_t framebuffers[2] = {0};
gpu_packet_t ord_tbl[2][ORD_TBL_CAPACITY] = {0};

// from the gpu side
int fb_present_next = -1; // which framebuffer is the gpu currently scanning out to the tv, -1 = no frame ready yet
int fb_drawing = 0; // which framebuffer is the gpu currently drawing to

// from the cpu side
int ord_tbl_being_read = -1; // which ordering index is the renderer currently reading?
int ord_tbl_to_fill = 0; // which ordering table index should the renderer currently submit packets into

int res_x = 0;
int res_y = 0;
uint32_t* next_primitive = NULL;
int depth_bias = 0;

video_mode_t video_mode = {.bits = {
    .ntsc0_pal1 = 0,
    .window0_fullscreen1 = 1,
    .widescreen_off0_on1 = 0,
    .vsync_frames = 1,
}};

int event_vblank = -1;
int frame_counter = 0;
int hblank_counter_coarse = 0;
int hblank_counter_prev = 0;
int frames_to_blank = 2;

gte_matrix_t view_matrix = {0};

scalar_t curr_dt = SCALAR(1.0 / 30.0);

texture_entry_t textures_level[MAX_TEXTURE_COUNT] = {0};
texture_entry_t textures_entity[MAX_TEXTURE_COUNT] = {0};
texture_entry_t textures_misc[MAX_TEXTURE_COUNT] = {0};
texture_entry_t textures_weapon[MAX_TEXTURE_COUNT] = {0};
texture_entry_t textures_persistent[MAX_TEXTURE_COUNT] = {0};

void vblank_callback(void) {
    ++frame_counter;
}

void hblank_overflow_callback(void) {
    hblank_counter_coarse++;
}

void wait_for_vsync() {
    if (event_vblank != -1) kernel_wait_event(event_vblank);
}

void init_vsync(void) {
    kernel_enter_critical_section(); // we must not interrupt the cpu during the sacred rituals
    event_vblank = kernel_open_event(0xF2000003, 0x0002, 0x2000, 0);
    if (event_vblank != -1) kernel_enable_event(event_vblank);
    kernel_exit_critical_section();
}

void init_time(void) {
    TIMER_MODE(1) = TIMER_SYNC_ENABLE | TIMER_USE_HBLANK | TIMER_IRQ_AFTER_OVERFLOW | TIMER_IRQ_REPEAT;
    kernel_enter_critical_section();
    InterruptCallback(IRQ_CHN_TIMER1, &hblank_overflow_callback);
    kernel_exit_critical_section();
}

void set_framebuffer(int index, gpu_vertex_t top_left, gpu_vertex_t size) {
    if (index < 0 || index >= 2) {
        printf("invalid framebuffer index %i - must be between 0 and %i\n", index, 2);
        return;
    }
    framebuffers[index].size.x     = size.x;
    framebuffers[index].size.y     = size.y;
    framebuffers[index].top_left.x = top_left.x;
    framebuffers[index].top_left.y = top_left.y;
    framebuffers[index].pre_frame[0] = 0x00FFFFFF;
    framebuffers[index].pre_frame[1] = as_u32(&(gpu_cmd_gp0_draw_area_t){
        .x              = (unsigned long)framebuffers[index].top_left.x,
        .y              = (unsigned long)framebuffers[index].top_left.y,
        .attribute_type = CMD_ATTRIBUTE_DRAW_AREA_TOP_LEFT,
        .gp0_type       = GPU_CMD_GP0_ENV,
    });
    framebuffers[index].pre_frame[2] = as_u32(&(gpu_cmd_gp0_draw_area_t){
        .x              = (unsigned long)(framebuffers[index].top_left.x + framebuffers[index].size.x - 1),
        .y              = (unsigned long)(framebuffers[index].top_left.y + framebuffers[index].size.y - 1),
        .attribute_type = CMD_ATTRIBUTE_DRAW_AREA_BOTTOM_RIGHT,
        .gp0_type       = GPU_CMD_GP0_ENV,
    });
    framebuffers[index].pre_frame[3] = as_u32(&(gpu_cmd_gp0_draw_offset_t){
        .x              = (int32_t)(framebuffers[index].top_left.x),
        .y              = (int32_t)(framebuffers[index].top_left.y),
        .attribute_type = CMD_ATTRIBUTE_DRAW_OFFSET,
        .gp0_type       = GPU_CMD_GP0_ENV,
    });
}

void trans_to_draw_buffer(uint32_t index) {
    framebuffers[index].pre_frame[0] = as_u32(&(gpu_packet_t){
        .next = ord_tbl[ord_tbl_to_fill][ORD_TBL_CAPACITY - 1].next,
        .length = 3
    });
    ord_tbl[ord_tbl_to_fill][ORD_TBL_CAPACITY - 1] = (gpu_packet_t) {
        .next = (uint32_t)&framebuffers[index].pre_frame[0],
        .length = 0,
    };
}

void trans_to_present_buffer(uint32_t index) {
    GPU_GP1 = as_u32(&(gpu_cmd_gp1_display_area_start_t){
        .x        = framebuffers[index].top_left.x,
        .y        = framebuffers[index].top_left.y,
        .gp1_type = GPU_CMD_GP1_DISPLAY_AREA_START,
    });
}

void set_enable_display(int enable) {
    GPU_GP1 = as_u32(&(gpu_cmd_gp1_display_mask_t) {
        .enable = !enable,
        .gp1_type = GPU_CMD_GP1_DISPLAY_MASK
    });
}

void gpu_sync(void) {
    if (GPU_STAT->dma_direction == 0) {
        while (GPU_STAT->ready_for_gpu_write == 0) NOP();
    }
    else {
        while (DMA_CHANNEL_CONTROL(DMA_GPU) & DMA_BUSY) NOP();
        while (GPU_STAT->ready_for_gpu_write == 0) NOP();
        GPU_GP1 = as_u32(&(gpu_cmd_gp1_dma_direction_t) {
            .dma_direction = CMD_DMA_DIRECTION_OFF,
            .gp1_type = GPU_CMD_GP1_DMA_DIRECTION
        });
    }
}

void clear_ord_tbl(int index) {
    if (index < 0 || index >= 2) return;
    DMA_CONTROL |= DMA_CHANNEL_ENABLE(DMA_OTC);
    DMA_BASE_ADDR(DMA_OTC) = (uint32_t)&ord_tbl[index][ORD_TBL_CAPACITY-1];
    DMA_BLOCK_CONTROL(DMA_OTC) = ORD_TBL_CAPACITY;
    DMA_CHANNEL_CONTROL(DMA_OTC) = (DMA_TO_RAM | DMA_START | DMA_FORCE_START | DMA_TO_DEVICE | DMA_BURST_MODE);
    while (DMA_CHANNEL_CONTROL(DMA_OTC) & DMA_BUSY) NOP();
}

void start_ord_tbl_dma(int index) {
    if (index < 0 || index >= 2) return;
    GPU_GP1 = as_u32(&(gpu_cmd_gp1_dma_direction_t) {
        .dma_direction = CMD_DMA_DIRECTION_GP0_WRITE,
        .gp1_type = GPU_CMD_GP1_DMA_DIRECTION
    });
    DMA_CONTROL |= DMA_CHANNEL_ENABLE(DMA_GPU);
    DMA_BASE_ADDR(DMA_GPU) = (uint32_t)&ord_tbl[index][ORD_TBL_CAPACITY-1];
    DMA_CHANNEL_CONTROL(DMA_GPU) = (DMA_LINKED_LIST_MODE | DMA_START | DMA_TO_DEVICE);
}

void renderer_init(void) {
    res_x = 512;
    res_y = 240;
    reset_gpu();
    reset_gte(res_x, res_y, ORD_TBL_LENGTH);
    set_video_output(res_x, res_y, video_mode.bits.ntsc0_pal1);
    set_framebuffer(0, (gpu_vertex_t){0, 0}, (gpu_vertex_t){res_x, res_y});
    set_framebuffer(1, (gpu_vertex_t){0, res_y}, (gpu_vertex_t){res_x, res_y});
    set_enable_display(0);
    renderer_psx_clear_vram((svec2_t){0, 0}, (svec2_t){1023, 511}, (pixel32_t){0, 0, 0, 255});
    init_vsync();
    init_time();
    texture_pool_init(0, 512, 0, 256);
    texture_pool_init(1, 512, 256, 256);
    texture_pool_init(2, 768, 0, 256);
    texture_pool_init(3, 768, 256, 256);
}

void renderer_begin_frame(void) {
    mem_stack_release(STACK_TEMP);
    uint32_t* primitive_buffer_on_temp_stack = (uint32_t*)mem_stack_alloc(2 * 128 * KiB, STACK_TEMP);
    next_primitive = &primitive_buffer_on_temp_stack[ord_tbl_to_fill * ((128 * KiB) / sizeof(uint32_t))];
    renderer_set_depth_bias(0);
    clear_ord_tbl(ord_tbl_to_fill);
    trans_to_draw_buffer(fb_drawing);
}

void renderer_end_frame(void) {
    renderer_tick_fade();

    // finish the currently rendering frame (fb_drawing, ord_tbl_being_read)
    gpu_sync();
    wait_for_vsync();

    // poke the gpu to have it scan out the newly rendered frame
    trans_to_present_buffer(fb_present_next);
    fb_present_next = fb_drawing;
    fb_drawing = (fb_drawing + 1) % 2;

    // send the newly created command list to the gpu via dma
    ord_tbl_being_read = ord_tbl_to_fill;
    ord_tbl_to_fill = (ord_tbl_to_fill + 1) % 2;
    start_ord_tbl_dma(ord_tbl_being_read);

    if (frames_to_blank > 0) {
        set_enable_display(0);
        frames_to_blank--;
    }
    else if (frames_to_blank == 0) {
        set_enable_display(1);
        frames_to_blank--;
    }
}

void renderer_set_view(const transform_t* view_transform) {
    // translation vector
    GTE_CTRL_SET_IMM(GTE_CTRL_TRX, -view_transform->position.x / ONE);
    GTE_CTRL_SET_IMM(GTE_CTRL_TRY, -view_transform->position.y / ONE);
    GTE_CTRL_SET_IMM(GTE_CTRL_TRZ, -view_transform->position.z / ONE);

    // rotation - calculate values
    const scalar_t sx = trig_sin(view_transform->rotation.x);
    const scalar_t sy = trig_sin(view_transform->rotation.y);
    const scalar_t sz = trig_sin(view_transform->rotation.z);
    const scalar_t cx = trig_cos(view_transform->rotation.x);
    const scalar_t cy = trig_cos(view_transform->rotation.y);
    const scalar_t cz = trig_cos(view_transform->rotation.z);
    const scalar_t sx_sz = scalar_mul(sx, sz);
    const scalar_t sx_cy = scalar_mul(sx, cy);
    const scalar_t sx_cz = scalar_mul(sx, cz);
    const scalar_t cx_sz = scalar_mul(cx, sz);
    const scalar_t cx_cy = scalar_mul(cx, cy);
    const scalar_t cx_cz = scalar_mul(cx, cz);
    const scalar_t sx_sy_sz = scalar_mul(sx_sz, sy);
    const scalar_t sx_sy_cz = scalar_mul(sx_cz, sy);
    const scalar_t cx_sy_cz = scalar_mul(cx_cz, sy);
    const scalar_t cx_sy_sz = scalar_mul(cx_sz, sy);

    // rotation - construct final rotation matrix
    view_matrix.val[0][0] = SCALAR_TO_F12(cx_cz); view_matrix.val[0][1] = SCALAR_TO_F12(sx_sy_cz - cx_sz); view_matrix.val[0][2] = SCALAR_TO_F12(cx_sy_cz + sx_sz);
    view_matrix.val[1][0] = SCALAR_TO_F12(cx_sz); view_matrix.val[1][1] = SCALAR_TO_F12(sx_sy_sz + cx_cz); view_matrix.val[1][2] = SCALAR_TO_F12(cx_sy_sz - sx_cz);
    view_matrix.val[2][0] = SCALAR_TO_F12(-sy);   view_matrix.val[2][1] = SCALAR_TO_F12(sx_cy);            view_matrix.val[2][2] = SCALAR_TO_F12(cx_cy);
    GTE_CTRL_SET_IMM(GTE_CTRL_RT11RT12, view_matrix.u32[0]);
    GTE_CTRL_SET_IMM(GTE_CTRL_RT13RT21, view_matrix.u32[1]);
    GTE_CTRL_SET_IMM(GTE_CTRL_RT22RT23, view_matrix.u32[2]);
    GTE_CTRL_SET_IMM(GTE_CTRL_RT31RT32, view_matrix.u32[3]);
    GTE_CTRL_SET_IMM(GTE_CTRL_RT33,     view_matrix.u32[4]);
}

void renderer_clear_fb(pixel32_t color) {
    uint32_t* fill = next_primitive;
    next_primitive += 4;
    fill[0] = as_u32(&(gpu_packet_t){
        .next = ord_tbl[ord_tbl_to_fill][ORD_TBL_LENGTH - 1].next,
        .length = 3
    });
    fill[1] = as_u32(&(gpu_cmd_gp0_misc_t){
        .color     = {color.r, color.g, color.b},
        .misc_type = CMD_MISC_FILL_RECT,
        .gp0_type  = GPU_CMD_GP0_MISC,
    });
    fill[2] = as_u32(&(gpu_vertex_t){
        .x = (int16_t)(framebuffers[fb_drawing].top_left.x),
        .y = (int16_t)(framebuffers[fb_drawing].top_left.y),
    });
    fill[3] = as_u32(&(gpu_vertex_t){
        .x = (int16_t)(framebuffers[fb_drawing].size.x),
        .y = (int16_t)(framebuffers[fb_drawing].size.y),
    });
    ord_tbl[ord_tbl_to_fill][ORD_TBL_LENGTH - 1] = (gpu_packet_t) {
        .next = (uint32_t)&fill[0],
        .length = 0,
    };
}

void renderer_draw_mesh_shaded(mesh_t* mesh, const transform_t* model_transform, int local, int facing_camera) {
    const size_t n_verts = (mesh->n_triangles * 3) + (mesh->n_quads * 4);
    int vertices_ready = 0;
    int vertex_map_cursor = 0;
    int unique_gte_cursor = 0;
    int unique_store_cursor = 0;
    int first_time = 1;

    gpu_vertex_t vec = {0};
    int z = 0;

    // transform the 3d geometry
    for (size_t i = 0; i < n_verts; ++i) {
        // get the vertex pipeline going first, then we can read from it
        if (!first_time) {
            // otherwise store transformed vertices to outputs
            switch (unique_store_cursor % 3) {
                case 0: GTE_DATA_GET_PTR(GTE_DATA_SXY0, &vec, 0); GTE_DATA_GET_PTR(GTE_DATA_SZ0, &z, 0); break;
                case 1: GTE_DATA_GET_PTR(GTE_DATA_SXY1, &vec, 0); GTE_DATA_GET_PTR(GTE_DATA_SZ1, &z, 0); break;
                case 2: GTE_DATA_GET_PTR(GTE_DATA_SXY2, &vec, 0); GTE_DATA_GET_PTR(GTE_DATA_SZ2, &z, 0); break;
            }
            ++unique_store_cursor;
            --vertices_ready;
        }

        if (vertices_ready == 0) {
            GTE_DATA_SET_PTR(GTE_DATA_VXY0, &mesh->uniques[unique_gte_cursor].vxy, 0);
            GTE_DATA_SET_PTR(GTE_DATA_VZ0, &mesh->uniques[unique_gte_cursor].vz, 4);
            GTE_DATA_SET_PTR(GTE_DATA_VXY1, &mesh->uniques[unique_gte_cursor].vxy, 8);
            GTE_DATA_SET_PTR(GTE_DATA_VZ1, &mesh->uniques[unique_gte_cursor].vz, 12);
            GTE_DATA_SET_PTR(GTE_DATA_VXY2, &mesh->uniques[unique_gte_cursor].vxy, 16);
            GTE_DATA_SET_PTR(GTE_DATA_VZ2, &mesh->uniques[unique_gte_cursor].vz, 20);
            GTE_COMMAND_N(GTE_RTPT);
            unique_gte_cursor += 3;
            vertices_ready += 3;
        }

        while (!first_time && mesh->vertex_map[vertex_map_cursor].fetch_new_vertex == 0) {
            if (mesh->vertex_map[vertex_map_cursor].type == 0) { // triangle
                switch (mesh->vertex_map[vertex_map_cursor].vertex_index) { // position
                    case 0: mesh->cmd_triangles[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].position0 = vec; break;
                    case 1: mesh->cmd_triangles[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].position1 = vec; break;
                    case 2: mesh->cmd_triangles[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].position2 = vec; break;
                    case 3: break;
                }
                mesh->cmd_triangles[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].uv2.sum_z = z;
            }
            else { // quad
                switch (mesh->vertex_map[vertex_map_cursor].vertex_index) { // position
                    case 0: mesh->cmd_quads[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].position0 = vec; break;
                    case 1: mesh->cmd_quads[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].position1 = vec; break;
                    case 2: mesh->cmd_quads[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].position2 = vec; break;
                    case 3: mesh->cmd_quads[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].position3 = vec; break;
                }
                mesh->cmd_quads[ord_tbl_to_fill][mesh->vertex_map[vertex_map_cursor].face_index].uv2.sum_z = z;
            }
        }

        first_time = 0;
    }

    // add the geometry to the command list
    for (size_t i = 0; i < mesh->n_triangles; ++i) {
        const int depth = mesh->cmd_triangles[ord_tbl_to_fill][i].uv2.sum_z / 3;
        const int biased_depth = depth + depth_bias;
        if (biased_depth <= 0 || biased_depth >= ORD_TBL_LENGTH) continue;
        mesh->cmd_triangles[ord_tbl_to_fill][i].header.next = ord_tbl[ord_tbl_to_fill][biased_depth].next;
        ord_tbl[ord_tbl_to_fill][biased_depth].next = (uint32_t)&mesh->cmd_triangles[ord_tbl_to_fill][i].header;
    }
    for (size_t i = 0; i < mesh->n_quads; ++i) {
        const int depth = mesh->cmd_quads[ord_tbl_to_fill][i].uv2.sum_z / 4;
        const int biased_depth = depth + depth_bias;
        if (biased_depth <= 0 || biased_depth >= ORD_TBL_LENGTH) continue;
        mesh->cmd_quads[ord_tbl_to_fill][i].header.next = ord_tbl[ord_tbl_to_fill][biased_depth].next;
        ord_tbl[ord_tbl_to_fill][biased_depth].next = (uint32_t)&mesh->cmd_quads[ord_tbl_to_fill][i].header;
    }
}

void renderer_draw_2d_quad(vec2_t tl, vec2_t tr, vec2_t bl, vec2_t br, vec2_t uv_tl, vec2_t uv_br, pixel32_t color, int depth, int texture_id, texture_category_t category) {
    const int biased_depth = depth + depth_bias;
    if (biased_depth < 0 || biased_depth >= ORD_TBL_LENGTH) return;

    if (video_mode.bits.ntsc0_pal1 == 0) {
        tl.y -= SCALAR(16);
        tr.y -= SCALAR(16);
        bl.y -= SCALAR(16);
        br.y -= SCALAR(16);
    }

    texture_entry_t* entry = renderer_get_texture_entry(category, texture_id);

    uint32_t* quad = next_primitive;
    next_primitive += 10;

    // insert new packet into ordering table
    quad[0] = as_u32(&(gpu_packet_t){
        .next = ord_tbl[ord_tbl_to_fill][biased_depth].next,
        .length = 9
    });
    quad[1] = as_u32(&(gpu_cmd_gp0_polygon_t){
        .color               = {color.r, color.g, color.b},
        .ignore_vertex_color = 0,
        .semi_transparent    = 0,
        .textured            = 1,
        .quad                = 1,
        .gouraud_shaded      = 0,
        .gp0_type            = GPU_CMD_GP0_POLY,
    });
    quad[2] = as_u32(&(gpu_vertex_t){tl.x / ONE, tl.y / ONE});
    quad[3] = as_u32(&(gpu_uv_t){.u = (uv_tl.x / ONE) + entry->pool_offset_u, .v = (uv_tl.y / ONE) + entry->pool_offset_v, .clut = entry->clut});
    quad[4] = as_u32(&(gpu_vertex_t){tr.x / ONE, tr.y / ONE});
    quad[5] = as_u32(&(gpu_uv_t){.u = (uv_br.x / ONE) + entry->pool_offset_u, .v = (uv_tl.y / ONE) + entry->pool_offset_v, .page = entry->tpage});
    quad[6] = as_u32(&(gpu_vertex_t){bl.x / ONE, bl.y / ONE});
    quad[7] = as_u32(&(gpu_uv_t){.u = (uv_tl.x / ONE) + entry->pool_offset_u, .v = (uv_br.y / ONE) + entry->pool_offset_v, .sum_z = 0});
    quad[8] = as_u32(&(gpu_vertex_t){br.x / ONE, br.y / ONE});
    quad[9] = as_u32(&(gpu_uv_t){.u = (uv_br.x / ONE) + entry->pool_offset_u, .v = (uv_br.y / ONE) + entry->pool_offset_v});
    ord_tbl[ord_tbl_to_fill][biased_depth] = (gpu_packet_t) {
        .next = (uint32_t)&quad[0],
        .length = 0,
    };
}

void renderer_draw_2d_line(vec2_t v0, vec2_t v1, pixel32_t color, int depth) {
    const int biased_depth = depth + depth_bias;
    if (biased_depth < 0 || biased_depth >= ORD_TBL_LENGTH) return;

    if (video_mode.bits.ntsc0_pal1 == 0) {
        v0.y -= SCALAR(16);
        v1.y -= SCALAR(16);
    }

    uint32_t* line = next_primitive;
    next_primitive += 4;

    line[0] = as_u32(&(gpu_packet_t){
        .next = ord_tbl[ord_tbl_to_fill][biased_depth].next,
        .length = 3
    });
    line[1] = as_u32(&(gpu_cmd_gp0_line_t){
        .color = {color.r, color.g, color.b},
        .semi_transparent = 0,
        .polyline = 0,
        .gouraud_shaded = 0,
        .gp0_type = GPU_CMD_GP0_LINE,
    });
    line[2] = as_u32(&(gpu_vertex_t){(v0.x / ONE) + (res_x / 2), (v0.y / ONE) + (res_y / 2)});
    line[3] = as_u32(&(gpu_vertex_t){(v1.x / ONE) + (res_x / 2), (v1.y / ONE) + (res_y / 2)});
    ord_tbl[ord_tbl_to_fill][biased_depth] = (gpu_packet_t) {
        .next = (uint32_t)&line[0],
        .length = 0,
    };
}

void renderer_apply_fade(scalar_t fade_level) {
    int fade = fade_level / ONE;
    if (fade <= 0) return;
    if (fade > 255) fade = 255;
    fade *= fade;
    fade /= 255;

    uint32_t* rectangle = next_primitive;
    next_primitive += 4;
    rectangle[0] = as_u32(&(gpu_packet_t){
        .next = ord_tbl[ord_tbl_to_fill][0].next,
        .length = 3,
    });
    rectangle[1] = as_u32(&(gpu_cmd_gp0_rectangle_t){
        .color               = {fade, fade, fade},
        .ignore_vertex_color = 1,
        .semi_transparent    = 1,
        .textured            = 0,
        .size                = 0,
        .gp0_type            = GPU_CMD_GP0_RECT,
    });
    rectangle[2] = as_u32(&(gpu_vertex_t){0, 0});
    rectangle[3] = as_u32(&(gpu_vertex_t){framebuffers[fb_drawing].size.x, framebuffers[fb_drawing].size.y});
    ord_tbl[ord_tbl_to_fill][0] = (gpu_packet_t) {
        .next = (uint32_t)&rectangle[0],
        .length = 0,
    };

    uint32_t* tex_page = next_primitive;
    next_primitive += 8;
    tex_page[0] = as_u32(&(gpu_packet_t){
        .next = ord_tbl[ord_tbl_to_fill][0].next,
        .length = 1,
    });
    tex_page[1] = as_u32(&(gpu_cmd_gp0_tex_page_t){
        .tex_page = (gpu_tex_page_t){
            .x_by_64 = 0,
            .y_by_256 = 0,
            .semi_transparency = 2,
            .enable_dither = 0,
            .draw_to_display_area = 0,
            .y_by_512 = 0,
            .flip_x = 0,
            .flip_y = 0,
            .unused = 0,
        },
        .attribute_type = CMD_ATTRIBUTE_TEX_PAGE,
        .gp0_type = GPU_CMD_GP0_ENV,
    });
    ord_tbl[ord_tbl_to_fill][0] = (gpu_packet_t) {
        .next = (uint32_t)&tex_page[0],
        .length = 0,
    };
}

void renderer_debug_draw_line(vec3_t v0, vec3_t v1, pixel32_t color, const transform_t* model_transform) {
    (void)v0;
    (void)v1;
    (void)color;
    (void)model_transform;
}

void renderer_upload_texture(const texture_cpu_t* texture, int index, texture_category_t category) {
    // Calculate VRAM width based on bpp
    assert(texture != NULL);
    uint32_t width = (uint32_t)texture->width;
    uint32_t height = (uint32_t)texture->height;
    if (width == 0) width = 256;
    if (height == 0) height = 256;
    if (texture->bits_per_pixel == 8) width /= 2;
    else if (texture->bits_per_pixel == 4) width /= 4;

    // Allocate texture and palette in VRAM, nudging certain formats to certain pools if possible
    int texture_id = -1;
    int texture_pool_id = -1;
    int palette_id = -1;
    int palette_pool_id = -1;

    int priorities_default[] = {0, 1, 2, 3};
    int priorities_small[] = {2, 1, 0, 3};
    int priorities_palette[] = {3, 2, 1, 0};

    int* priority_set = priorities_default;
    if ((width <= 64) || (width <= 64)) {
        priority_set = priorities_small;
    }

    for (int pool_id = 0; pool_id < 4; ++pool_id) {
        texture_id = texture_pool_alloc(priority_set[pool_id], width, height);
        if (texture_id >= 0) {
            texture_pool_id = priority_set[pool_id];
            break;
        }
    }

    if (texture_id < 0) {
        printf("[ERROR] Failed to allocate %i bit texture with index %i and resolution (%ix%i)\n", texture->bits_per_pixel, index, texture->width ? texture->width : 256, height);
        return;
    }

    for (int pool_id = 0; pool_id < 4; ++pool_id) {
        palette_id = texture_pool_alloc(priorities_palette[pool_id], (1 << texture->bits_per_pixel), texture->palette_count);
        if (palette_id >= 0) {
            palette_pool_id = priorities_palette[pool_id];
            break;
        }
    }

    if (palette_id < 0) {
        printf("[ERROR] Failed to allocate palette\n");
        return;
    }

    // Upload texture pixels to VRAM
    const rect_t texture_rect = texture_pool_rect(texture_pool_id, texture_id);
    const rect_t palette_rect = texture_pool_rect(palette_pool_id, palette_id);
    LoadImage((RECT*)&texture_rect, (uint32_t*)texture->data);
    LoadImage((RECT*)&palette_rect, (uint32_t*)texture->palette);
    DrawSync(0);

    // Calculate texture metadata
    /*if (texture->bits_per_pixel == 16)*/ uint16_t texture_mode = 2;
    if (texture->bits_per_pixel == 8) texture_mode = 1;
    else if (texture->bits_per_pixel == 4) texture_mode = 0;
    else printf("[WARN] texture->bits_per_pixel: got %i, expected 4, 8, or 16\n", texture->bits_per_pixel);

    // Store texture metadata
    uint32_t offset_u = texture_rect.x;
    if (texture->bits_per_pixel == 8) offset_u *= 2;
    else if (texture->bits_per_pixel == 4) offset_u *= 4;

    const texture_entry_t tex_entry = {
        .tpage = getTPage(texture_mode, 0, texture_rect.x, texture_rect.y),
        .clut = getClut(palette_rect.x, palette_rect.y),
        .width = texture->width,
        .height = texture->height,
        .pool_offset_u = (uint8_t)(offset_u & 0xFF),
        .pool_offset_v = (uint8_t)(texture_rect.y & 0xFF),
        .texture_pool_id = texture_pool_id,
        .texture_entry_id = texture_id,
        .palette_pool_id = palette_pool_id,
        .palette_entry_id = palette_id,
        .allocated = 1,
        .average_color = texture->avg_color,
    };

    switch (category) {
        case TEX_CAT_LEVEL: textures_level[index] = tex_entry; break;
        case TEX_CAT_ENTITY: textures_entity[index] = tex_entry; break;
        case TEX_CAT_WEAPON: textures_weapon[index] = tex_entry; break;
        case TEX_CAT_MISC: textures_misc[index] = tex_entry; break;
        case TEX_CAT_PERSISTENT: textures_persistent[index] = tex_entry; break;
        default: break;
    }
}

void renderer_set_video_mode(video_mode_t new_video_mode) {
    video_mode_t old_video_mode = video_mode;
    video_mode = new_video_mode;

    int enter_pal = (old_video_mode.bits.ntsc0_pal1 == 0) && (new_video_mode.bits.ntsc0_pal1 == 1);
    int enter_ntsc = (old_video_mode.bits.ntsc0_pal1 == 1) && (new_video_mode.bits.ntsc0_pal1 == 0);

    if (enter_pal || enter_ntsc) {
        set_video_output(res_x, res_y, video_mode.bits.ntsc0_pal1);
    }
}

video_mode_t renderer_get_video_mode(void) {
    return video_mode;
}

#define HBLANKS_PER_SECOND ((15734 + 15625) / 2)

scalar_t renderer_delta_time(dt_flags_t flags) {
    if (flags == DT_TICK) {
        const int hblank_counter_curr = (hblank_counter_coarse * 65536) + TIMER_COUNT(1);
        const int delta = hblank_counter_curr - hblank_counter_prev;
        hblank_counter_prev = hblank_counter_curr;
        curr_dt = (scalar_t)(((int64_t)delta * ONE) / HBLANKS_PER_SECOND);
    }
    return curr_dt;
}

int renderer_should_close(void) {
    return 0;
}

void renderer_set_depth_bias(int bias) {
    depth_bias = bias;
}

int renderer_n_meshes_drawn(void) {
    return 0;
}

int renderer_width(void) {
    return res_x;
}

int renderer_height(void) {
    return res_y;
}

texture_entry_t* renderer_get_texture_entry(texture_category_t category, int texture_id) {
    if (texture_id >= 0) {
        switch (category) {
            case TEX_CAT_NONE: return NULL;
            case TEX_CAT_LEVEL: return &textures_level[texture_id];
            case TEX_CAT_ENTITY: return &textures_entity[texture_id];
            case TEX_CAT_WEAPON: return &textures_weapon[texture_id];
            case TEX_CAT_MISC: return &textures_misc[texture_id];
            case TEX_CAT_PERSISTENT: return &textures_persistent[texture_id];
            default: printf("[ERROR] Invalid texture category %i\n", (int)category); return NULL;
        }
    }
    return NULL;
}

void renderer_psx_clear_vram(svec2_t top_left, svec2_t size, pixel32_t color) {
    wait_for_gp0_ready();
    GPU_GP0 = as_u32(&(gpu_cmd_gp0_misc_t){
        .color     = {color.r, color.g, color.b},
        .misc_type = CMD_MISC_FILL_RECT,
        .gp0_type  = GPU_CMD_GP0_MISC,
    });
    GPU_GP0 = as_u32(&(gpu_vertex_t){
        .x = top_left.x,
        .y = top_left.y,
    });
    GPU_GP0 = as_u32(&(gpu_vertex_t){
        .x = size.x,
        .y = size.y,
    });
    wait_for_gp0_ready();
}
