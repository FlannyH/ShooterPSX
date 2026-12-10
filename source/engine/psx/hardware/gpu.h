#ifndef GPU_H
#define GPU_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

typedef struct {
    uint32_t tex_page_x_base_by_64   : 4;
    uint32_t tex_page_y_base_by_256  : 1;
    uint32_t semi_transparency       : 2; // 0: average, 1: additive, 2: subtractive, 3: 25% additive
    uint32_t tex_pagecolor_depth     : 2; // 0: 4-bit indexed, 1: 8-bit indexed, 2: 15-bit direct, 3: ???
    uint32_t dither_enabled          : 1;
    uint32_t draw_to_display_area    : 1;
    uint32_t enable_mask_test        : 1; // 0: ignore mask bit, 1: only draw if bit
    uint32_t write_mask              : 1;
    uint32_t interlace_field         : 1;
    uint32_t flip_horizontally       : 1; // only works on v1 GPU
    uint32_t tex_page_y_base_by_512  : 1; // only for 2 MB VRAM
    uint32_t res_x1                  : 2; // if res_x2 is 0,  0: 256, 1=320, 2=512, 3=640
    uint32_t res_x2                  : 1; // 0: use res_x1, 1: width = 368
    uint32_t res_y                   : 1; // 0: single-line (e.g. 240p), 1: double-line (e.g. 480p)
    uint32_t is_pal                  : 1; // 0: NTSC 60 Hz, 1: PAL 50 Hz
    uint32_t color_depth             : 1; // 0: 15-bit, 1: 24-bit
    uint32_t interlaced              : 1;
    uint32_t display_enabled         : 1;
    uint32_t interrupt_request       : 1;
    uint32_t data_request            : 1;
    uint32_t ready_for_command       : 1;
    uint32_t ready_for_gpu_read      : 1;
    uint32_t ready_for_gpu_write     : 1;
    uint32_t dma_direction           : 2;
    uint32_t drawing_even_or_odd     : 1;
} gpu_stat_t;

// Registers
#define GPU_GP0  (*(volatile uint32_t*)0x1F801810)
#define GPU_GP1  (*(volatile uint32_t*)0x1F801814)
#define GPU_STAT ((volatile gpu_stat_t*)0x1F801814)
#define GPU_READ GPU_GP0

// Command types
#define GPU_CMD_GP0_MISC              0
#define GPU_CMD_GP0_POLY              1
#define GPU_CMD_GP0_LINE              2
#define GPU_CMD_GP0_RECT              3
#define GPU_CMD_GP0_VRAM_TO_VRAM_BLIT 4
#define GPU_CMD_GP0_CPU_TO_VRAM_BLIT  5
#define GPU_CMD_GP0_VRAM_TO_CPU_BLIT  6
#define GPU_CMD_GP0_ENV               7

#define GPU_CMD_GP1_RESET_GPU          0x00
#define GPU_CMD_GP1_RESET_COMMANDS     0x01
#define GPU_CMD_GP1_ACK_IRQ1           0x02
#define GPU_CMD_GP1_DISPLAY_MASK       0x03
#define GPU_CMD_GP1_DMA_DIRECTION      0x04
#define GPU_CMD_GP1_DISPLAY_AREA_START 0x05
#define GPU_CMD_GP1_DISPLAY_RANGE_X    0x06
#define GPU_CMD_GP1_DISPLAY_RANGE_Y    0x07
#define GPU_CMD_GP1_DISPLAY_MODE       0x08
#define GPU_CMD_GP1_SET_VRAM_SIZE2     0x09
#define GPU_CMD_GP1_READ_GPU_REGISTER  0x10
#define GPU_CMD_GP1_SET_VRAM_SIZE1     0x20

#define CMD_MISC_NOP         0
#define CMD_MISC_CLEAR_CACHE 1
#define CMD_MISC_FILL_RECT   2

#define CMD_ATTRIBUTE_TEX_PAGE               1
#define CMD_ATTRIBUTE_TEX_WINDOW             2
#define CMD_ATTRIBUTE_DRAW_AREA_TOP_LEFT     3
#define CMD_ATTRIBUTE_DRAW_AREA_BOTTOM_RIGHT 4
#define CMD_ATTRIBUTE_DRAW_OFFSET            5
#define CMD_ATTRIBUTE_MASK_BIT               6

#define CMD_DMA_DIRECTION_OFF       0
#define CMD_DMA_DIRECTION_FIFO      1
#define CMD_DMA_DIRECTION_GP0_WRITE 2
#define CMD_DMA_DIRECTION_GP0_READ  3

#define GPU_RES_256 0
#define GPU_RES_320 1
#define GPU_RES_512 2
#define GPU_RES_640 3
#define GPU_RES_368 4

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} color24_t;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t _;
} color24_x8_t;

typedef struct {
    int16_t x;
    int16_t y;
} gpu_vertex_t;

typedef struct {
    uint8_t u; // pixels
    uint8_t v; // pixels
    union {
        uint16_t clut; // for vertex 0
        uint16_t page; // for vertex 1
        uint16_t sum_z; // for vertex 2
        uint16_t pad; // for vertex 3
    };
} gpu_uv_t;

typedef struct {
    uint16_t left_per_16;  // x coordinate of the rectangle's left edge, in steps of 16 pixels;
    uint16_t top;          // pixels
    uint16_t width_per_16; // rectangle's width, in steps of 16 pixels;
    uint16_t height;       // pixels
} gpu_params_rect_fill_t;

typedef struct {
    uint16_t x_by_64                : 4; // per 64 pixels
    uint16_t y_by_256               : 1; // per 256 pixels
    uint16_t semi_transparency      : 2; // 0: average, 1: additive, 2: subtractive, 3: 25% additive
    uint16_t color_depth            : 2; // 0: 4-bit indexed, 1: 8-bit indexed, 2: 15-bit direct, 3: ???
    uint16_t enable_dither          : 1; // only used in separate texpage primitive
    uint16_t draw_to_display_area   : 1; // only used in separate texpage primitive
    uint16_t y_by_512               : 1; // only useful if you have 2 MB VRAM
    uint16_t flip_x                 : 1; // only used in separate texpage primitive
    uint16_t flip_y                 : 1; // only used in separate texpage primitive
    uint16_t unused                 : 2; // should be 0
} gpu_tex_page_t;

typedef struct {
    uint32_t next : 24;
    uint32_t length : 8;
} gpu_packet_t;

typedef struct {
    color24_t color;
    uint8_t misc_type : 5; // CMD_MISC_*
    uint8_t gp0_type  : 3; // should be GPU_CMD_GP0_MISC (0)
} gpu_cmd_gp0_misc_t;

typedef struct {
    color24_t color;
    uint8_t ignore_vertex_color : 1; // 0: use vertex color, 1: ignore vertex color
    uint8_t semi_transparent    : 1; // 0: opaque,           1: semi-transparent
    uint8_t textured            : 1; // 0: untextured,       1: textured
    uint8_t quad                : 1; // 0: triangle,         1: quad
    uint8_t gouraud_shaded      : 1; // 0: flat shaded,      1: gouraud shaded
    uint8_t gp0_type            : 3; // should be GPU_CMD_GP0_POLY (1)
} gpu_cmd_gp0_polygon_t;

typedef struct {
    color24_t color;
    uint8_t _1               : 1; // unused
    uint8_t semi_transparent : 1; // 0 = opaque,      1 = semi-transparent
    uint8_t _0               : 1; // unused
    uint8_t polyline         : 1; // 0 = single line, 1 = polyline
    uint8_t gouraud_shaded   : 1; // 0 = flat shaded, 1 = gouraud shaded
    uint8_t gp0_type         : 3; // should be GPU_CMD_GP0_LINE (2)
} gpu_cmd_gp0_line_t;

typedef struct {
    color24_t color;
    uint8_t ignore_vertex_color : 1; // 0 = use vertex color, 1 = ignore vertex color
    uint8_t semi_transparent    : 1; // 0 = opaque,           1 = semi-transparent
    uint8_t textured            : 1; // 0 = untextured,       1 = textured
    uint8_t size                : 2; // 0 = variable size, 1 = color 1x1, 2 = texture 8x8, 3 = texture 16x16
    uint8_t gp0_type            : 3; // should be GPU_CMD_GP0_RECT (3)
} gpu_cmd_gp0_rectangle_t;

typedef struct {
    uint32_t _        : 29; // unused
    uint32_t gp0_type : 3;  // should be GPU_CMD_GP0_VRAM_TO_VRAM_BLIT (4)
    uint16_t source_x;
    uint16_t source_y;
    uint16_t destination_x;
    uint16_t destination_y;
    uint16_t size_x;
    uint16_t size_y;
} gpu_cmd_gp0_vram_to_vram_blit_t;

typedef struct {
    uint32_t _        : 29; // unused
    uint32_t gp0_type : 3;  // should be GPU_CMD_GP0_CPU_TO_VRAM_BLIT (5)
    uint16_t destination_x;
    uint16_t destination_y;
    uint16_t size_x;
    uint16_t size_y;
    // DMA the raw data to VRAM after this struct
} gpu_cmd_gp0_cpu_to_vram_blit_t;

typedef struct {
    uint32_t _        : 29; // unused
    uint32_t gp0_type : 3;  // should be GPU_CMD_GP0_VRAM_TO_CPU_BLIT (6)
    uint16_t source_x;
    uint16_t source_y;
    uint16_t size_x;
    uint16_t size_y;
    // DMA the raw data to the CPU after this struct
} gpu_cmd_gp0_vram_to_cpu_blit_t;

typedef struct {
    gpu_tex_page_t tex_page;
    uint8_t _;                  // should be 0
    uint8_t attribute_type : 5; // should be CMD_ATTRIBUTE_TEX_PAGE (1)
    uint8_t gp0_type       : 3; // should be GPU_CMD_GP0_ENV (7)
} gpu_cmd_gp0_tex_page_t;

typedef struct {
    uint32_t mask_x_per_8   : 5; // per 8 pixels
    uint32_t mask_y_per_8   : 5; // per 8 pixels
    uint32_t offset_x_per_8 : 5; // per 8 pixels
    uint32_t offset_y_per_8 : 5; // per 8 pixels
    uint32_t _              : 4; // unused
    uint32_t attribute_type : 5; // should be CMD_ATTRIBUTE_TEX_WINDOW (2)
    uint32_t gp0_type       : 3; // should be GPU_CMD_GP0_ENV (7)
} gpu_cmd_gp0_tex_window_t;

typedef struct {
    uint32_t x              : 10; // x coordinate in pixel
    uint32_t y              : 10; // y coordinate in pixel
    uint32_t _              : 4;  // unused
    uint32_t attribute_type : 5;  // should be CMD_ATTRIBUTE_DRAW_AREA_TOP_LEFT (3), or CMD_ATTRIBUTE_DRAW_AREA_BOTTOM_RIGHT (4)
    uint32_t gp0_type       : 3;  // should be GPU_CMD_GP0_ENV (7)
} gpu_cmd_gp0_draw_area_t;

typedef struct {
    int32_t x                       : 11; // pixels
    int32_t y                       : 11; // pixels
    uint32_t _              : 2;  // unused
    uint32_t attribute_type : 5;  // should be CMD_ATTRIBUTE_DRAW_OFFSET (5)
    uint32_t gp0_type       : 3;  // should be GPU_CMD_GP0_ENV (7)
} gpu_cmd_gp0_draw_offset_t;

typedef struct {
    uint32_t write_mask       : 1;
    uint32_t enable_mask_test : 1;  // 0: ignore mask bit, 1: only draw if bit
    uint32_t _                : 22; // unused
    uint32_t attribute_type   : 5;  // should be CMD_ATTRIBUTE_MASK_BIT (6)
    uint32_t gp0_type         : 3;  // should be GPU_CMD_GP0_ENV (7)
} gpu_cmd_gp0_mask_settings_t;

typedef struct {
    uint32_t _        : 24; // unused
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_RESET_GPU (0x00)
} gpu_cmd_gp1_reset_gpu_t;

typedef struct {
    uint32_t _        : 24; // unused
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_RESET_COMMANDS (0x01)
} gpu_cmd_gp1_reset_commands_t;

typedef struct {
    uint32_t _        : 24; // unused
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_ACK_IRQ1 (0x02)
} gpu_cmd_gp1_ack_irq1_t;

typedef struct {
    uint32_t enable   : 1; // 0 = render as usual, 1 = blank
    uint32_t _        : 23; // unused
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_DISPLAY_MASK (0x03)
} gpu_cmd_gp1_display_mask_t;

typedef struct {
    uint32_t dma_direction : 2;
    uint32_t _             : 22; // unused
    uint32_t gp1_type      : 8;  // should be GPU_CMD_GP1_DMA_DIRECTION (0x04)
} gpu_cmd_gp1_dma_direction_t;

typedef struct {
    uint32_t x        : 10; // pixels
    uint32_t y        : 9;  // pixels
    uint32_t _        : 5;  // unused
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_DISPLAY_AREA_START (0x05)
} gpu_cmd_gp1_display_area_start_t;

typedef struct {
    uint32_t x1       : 12; // video clock cycles since HSYNC
    uint32_t x2       : 12; // video clock cycles since HSYNC
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_DISPLAY_RANGE_X (0x06)
} gpu_cmd_gp1_display_range_x_t;

typedef struct {
    uint32_t y1       : 10; // scanlines since VSYNC
    uint32_t y2       : 10; // scanlines since VSYNC
    uint32_t _        : 4;  // unused
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_DISPLAY_RANGE_Y (0x07)
} gpu_cmd_gp1_display_range_y_t;

typedef struct {
    uint32_t res_x1            : 2; // if res_x2 is 0,  0: 256, 1=320, 2=512, 3=640
    uint32_t res_y             : 1; // 0: single-line (e.g. 240p), 1: double-line (e.g. 480p)
    uint32_t is_pal            : 1; // 0: NTSC 60 Hz, 1: PAL 50 Hz
    uint32_t color_depth       : 1; // 0: 15-bit, 1: 24-bit
    uint32_t interlaced        : 1;
    uint32_t res_x2            : 1;  // 0: use res_x1, 1: width = 368
    uint32_t flip_horizontally : 1;  // only works on v1 GPU
    uint32_t _                 : 16; // unused
    uint32_t gp1_type          : 8;  // should be GPU_CMD_GP1_DISPLAY_MODE (0x08)
} gpu_cmd_gp1_display_mode_t;

typedef struct {
    uint32_t register_index : 24; // which you can read immediately afterwards from GPU_READ
    uint32_t gp1_type       : 8;  // should be GPU_CMD_GP1_READ_GPU_REGISTER (0x10)
} gpu_cmd_gp1_read_register_t;

typedef struct {
    uint32_t allow_2mb_vram_usage : 1;  // 0: wrap y=0-511, 1: allow Y coordinates in 512-1023 range
    uint32_t _                    : 23; // unused
    uint32_t gp1_type             : 8;  // should be GPU_CMD_GP1_SET_VRAM_SIZE2 (0x09)
} gpu_cmd_gp1_set_vram_size2_t;

typedef struct {
    uint32_t unknown  : 24; // docs were very unclear on this one
    uint32_t gp1_type : 8;  // should be GPU_CMD_GP1_SET_VRAM_SIZE1 (0x20)
} gpu_cmd_gp1_set_vram_size1_t;

#ifdef __cplusplus
}
#endif

#endif
