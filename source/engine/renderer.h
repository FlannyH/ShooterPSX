#ifndef RENDERER_H
#define RENDERER_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _PSX
#elif defined(_NDS)
#include "nds/psx.h"
#else
#include "pc/psx.h"
#endif

#include "structs.h"
#include "vislist.h"
#include "texture.h"
#include "common.h"
#include "level.h"
#include "math/vec2.h"

#include <stdint.h>

#define ORD_TBL_CAPACITY 4096
#define ORD_TBL_RESERVED_SLOTS 1
#define ORD_TBL_LENGTH ((ORD_TBL_CAPACITY) - (ORD_TBL_RESERVED_SLOTS))
#define RES_Y_PAL 256
#define RES_Y_NTSC 240
#define N_SECTIONS_PLAYER_CAN_BE_IN_AT_ONCE 4
#define NO_TEXTURE 255
#define MAX_TEXTURE_COUNT 128
#define MAX_FADE_LEVEL (255 * ONE)

const static transform_t id_transform = { {0,0,0},{0,0,0}, {ONE, ONE, ONE} };
extern int widescreen;

typedef struct ALIGNED(4) {
    pixel32_t average_color;
    uint8_t allocated; // unallocated if 0, allocated otherwise
    uint8_t width; // 0 = 256
    uint8_t height; // 0 = 256
    uint8_t texture_pool_id; // invalid if set to 255
    uint8_t texture_entry_id; // invalid if set to 255
    uint8_t palette_pool_id; // invalid if set to 255
    uint8_t palette_entry_id; // invalid if set to 255
    uint16_t pool_offset_u;
    uint16_t pool_offset_v;
#ifdef _PSX
    uint16_t clut;
    uint16_t tpage;
#endif
} texture_entry_t;

typedef enum {
    DT_NO_TICK = 0,
    DT_TICK = 1,
} dt_flags_t;

typedef enum {
    BIT_OP_NONE = 0,
    BIT_OP_AND = 1, // for resetting bits
    BIT_OP_OR = 2, // for setting bits
    BIT_OP_XOR = 3, // for toggling bits
} bit_op_t;

typedef union {
    uint32_t u32;
    struct {
        uint32_t ntsc0_pal1 : 1;
        uint32_t window0_fullscreen1 : 1;
        uint32_t widescreen_off0_on1 : 1;
        uint32_t vsync_frames : 3;
    } bits;
} video_mode_t;

// Shared functions
void renderer_draw_model_shaded(const model_t* model, const transform_t* model_transform, visfield_t* vislist); // Draws a 3D model at a given transform using shaded triangle primitives
void renderer_draw_2d_quad_axis_aligned(vec2_t center, vec2_t size, vec2_t uv_tl, vec2_t uv_br, pixel32_t color, int depth, int texture_id, texture_category_t category);
void renderer_draw_text(vec2_t pos, const char* text, const int text_type, const int centered, const pixel32_t color);
void renderer_tick_fade(void);
void renderer_start_fade_in(scalar_t speed);
void renderer_start_fade_out(scalar_t speed);
void renderer_stop_fade(void);
int renderer_is_fading(void);
int renderer_get_fade_level(void);
void renderer_debug_draw_aabb(const aabb_t* box, pixel32_t color, const transform_t* model_transform);
void renderer_debug_draw_centered_box(vec3_t position, vec3_t size, pixel32_t color, const transform_t* model_transform);
void renderer_debug_draw_sphere(sphere_t sphere);
void renderer_free_texture(int index, texture_category_t category);
void renderer_free_texture_category(texture_category_t category);
int renderer_get_camera_level_section(vec3_t pos, const vislist_t vis);

// Platform specific functions
void renderer_init(void); // Initializes the renderer by configuring the GPU, setting the video mode, and preparing the drawing environment
void renderer_begin_frame(void); // preparing it for a new frame
void renderer_end_frame(void); // Draws the render queue, swaps the drawbuffer, clears the render queue, and applies the display environments
void renderer_set_view(const transform_t* view_transform); // Any 3D draw calls after this will use this view matrix
void renderer_clear_fb(pixel32_t color);
void renderer_draw_mesh_shaded(mesh_t* mesh, const transform_t* model_transform, int local, int facing_camera); // Draws a 3D mesh at a given transform using shaded triangle primitives. Setting local to 1 draws it relative to the camera view.
void renderer_draw_2d_quad(vec2_t tl, vec2_t tr, vec2_t bl, vec2_t br, vec2_t uv_tl, vec2_t uv_br, pixel32_t color, int depth, int texture_id, texture_category_t category);
void renderer_draw_2d_line(vec2_t v0, vec2_t v1, pixel32_t color, int depth);
void renderer_apply_fade(scalar_t fade_level);
void renderer_debug_draw_line(vec3_t v0, vec3_t v1, pixel32_t color, const transform_t* model_transform);
void renderer_upload_texture(const texture_cpu_t* texture, int index, texture_category_t category);
void renderer_set_video_mode(video_mode_t new_video_mode);
video_mode_t renderer_get_video_mode(void);
scalar_t renderer_delta_time(dt_flags_t flags);
int renderer_should_close(void);
void renderer_set_depth_bias(int bias);
int renderer_n_meshes_drawn(void);
int renderer_width(void);
int renderer_height(void);
texture_entry_t* renderer_get_texture_entry(texture_category_t category, int texture_id);

#ifdef _PC
void* renderer_get_window(void);
#endif

#ifdef _LEVEL_EDITOR
float* renderer_debug_perspective_matrix(void);
float* renderer_debug_view_matrix(void);
int renderer_debug_fetch_atlas(void);
void renderer_set_drawing_id(int id, int what); // what: 0 = none, 1 = entity, 2 = light
void renderer_update_window_res(int width, int height);
void renderer_update_lights(const light_t* const lights);
#endif

// todo: into math/?
inline uint8_t mul_8x8(const uint8_t a, const uint8_t b) {
    uint16_t c = ((uint16_t)a * (uint16_t)b) >> 8;
    if (c > 255) c = 255;
    return (uint8_t)c;
}

#ifdef _LEVEL_EDITOR
vec3_t renderer_get_forward_vector(void); // Used in the level editor to determine where to spawn new entities
#endif

#ifdef __cplusplus
}
#endif

#endif
