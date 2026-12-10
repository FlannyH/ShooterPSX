#ifndef GPU_POLY_H
#define GPU_POLY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "gpu.h"

typedef struct {
    gpu_packet_t          header;
    gpu_cmd_gp0_polygon_t command_color0; gpu_vertex_t position0;  gpu_uv_t uv0;
    color24_x8_t          color1;         gpu_vertex_t position1;  gpu_uv_t uv1;
    color24_x8_t          color2;         gpu_vertex_t position2;  gpu_uv_t uv2;
} gpu_triangle_shaded_textured_t;

typedef struct {
    gpu_packet_t          header;
    gpu_cmd_gp0_polygon_t command_color0; gpu_vertex_t position0;  gpu_uv_t uv0;
    color24_x8_t          color1;         gpu_vertex_t position1;  gpu_uv_t uv1;
    color24_x8_t          color2;         gpu_vertex_t position2;  gpu_uv_t uv2;
    color24_x8_t          color3;         gpu_vertex_t position3;  gpu_uv_t uv3;
} gpu_quad_shaded_textured_t;

#ifdef __cplusplus
}
#endif

#endif
