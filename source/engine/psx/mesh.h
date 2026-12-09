#ifndef MESH_PSX_H
#define MESH_PSX_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

typedef struct {
    uint16_t face_index : 12;
    uint16_t vertex_index : 2;
    uint16_t type : 1; // tri=0, quad=1
    uint16_t fetch_new_vertex : 1;
} face_vertex_t;

#ifdef __cplusplus
}
#endif

#endif
