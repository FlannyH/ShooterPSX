#include "mesh.h"
#include "renderer.h"
#include "hardware/gpu_poly.h"
#include "../mesh.h"
#include "../renderer.h"
#include "../memory.h"
#include "../common.h"
#include "../file.h"

#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

void precompute_tex_triangle(gpu_triangle_shaded_textured_t* cmd, const vertex_3d_t* vertices, texture_category_t tex_category);
void precompute_tex_quad(gpu_quad_shaded_textured_t* cmd, const vertex_3d_t* vertices, texture_category_t tex_category);

model_t* model_load(const char* path, int on_stack, stack_t stack, texture_category_t tex_category, int optimize_for_single_render_per_frame) {
    // Read the file and store it in the temporary stack
    uint32_t* file_data;
    size_t size;
    file_read(path, &file_data, &size, 1, STACK_TEMP);

    // Get header data
    const model_header_t* model_header = (model_header_t*)file_data;

    // Ensure FMSH header is valid
    if (model_header->file_magic != MAGIC_FMSH) { // "FMSH"
        printf("[ERROR] Error loading model '%s', file header is invalid!\n", path);
        return 0;
    }

    // Find the data sections
    const void* binary_section = &model_header[1];
    const mesh_desc_t* mesh_descriptions = (mesh_desc_t*)((intptr_t)binary_section + model_header->offset_mesh_desc);
    const vertex_3d_t* vertex_data = (vertex_3d_t*)((intptr_t)binary_section + model_header->offset_vertex_data);

    // Create a model object
	model_t* model;
	if (on_stack) {
		model = mem_stack_alloc(sizeof(model_t), stack);
		model->meshes = mem_stack_alloc(sizeof(mesh_t) * model_header->n_submeshes, stack);
	}
	else {
		model = mem_dynamic_alloc(sizeof(model_t), MEM_CAT_MODEL, path);
		model->meshes = mem_dynamic_alloc(sizeof(mesh_t) * model_header->n_submeshes, MEM_CAT_MESH, path);
	}
    model->n_meshes = model_header->n_submeshes;

    // Loop over each submesh and create a model
    uint8_t* mesh_name_cursor = (uint8_t*)((intptr_t)binary_section + model_header->offset_mesh_names);
    for (size_t mesh_id = 0; mesh_id < model_header->n_submeshes; ++mesh_id) {
        // Get mesh name length
        uint32_t mesh_name_length = *mesh_name_cursor++;
        mesh_name_length |= (*mesh_name_cursor++) << 8;
        mesh_name_length |= (*mesh_name_cursor++) << 16;
        mesh_name_length |= (*mesh_name_cursor++) << 24;

        // Allocate memory for mesh name
        char* string = NULL;
        if (on_stack) string = mem_stack_alloc(mesh_name_length + 1, stack);
        else          string = mem_dynamic_alloc(mesh_name_length + 1, MEM_CAT_MODEL, path);

        // Copy the data into it
        for (size_t i = 0; i < mesh_name_length; ++i) {
            string[i] = *mesh_name_cursor++;
        }

        // Null-terminate it
        string[mesh_name_length] = 0;

        // Create a mesh object
        model->meshes[mesh_id].n_triangles = mesh_descriptions[mesh_id].n_triangles;
        model->meshes[mesh_id].n_quads = mesh_descriptions[mesh_id].n_quads;
        model->meshes[mesh_id].bounds.min.x = mesh_descriptions[mesh_id].x_min;
        model->meshes[mesh_id].bounds.max.x = mesh_descriptions[mesh_id].x_max;
        model->meshes[mesh_id].bounds.min.y = mesh_descriptions[mesh_id].y_min;
        model->meshes[mesh_id].bounds.max.y = mesh_descriptions[mesh_id].y_max;
        model->meshes[mesh_id].bounds.min.z = mesh_descriptions[mesh_id].z_min;
        model->meshes[mesh_id].bounds.max.z = mesh_descriptions[mesh_id].z_max;
        model->meshes[mesh_id].name = string;
        model->meshes[mesh_id].name_hash = hash_string(string);
        model->meshes[mesh_id].optimized_for_single_render_per_frame = optimize_for_single_render_per_frame;

        // Pre-allocate the GPU primitive buffers - let's hope this fits!
        const size_t triangle_length = sizeof(gpu_triangle_shaded_textured_t);
        const size_t quad_length = sizeof(gpu_quad_shaded_textured_t);
        const size_t n_tris = model->meshes[mesh_id].n_triangles;
        const size_t n_quads = model->meshes[mesh_id].n_quads;
        const size_t n_verts = (n_tris * 3) + (n_quads * 4);

        if (on_stack) {
            for (int i = 0; i < 2; ++i) {
                model->meshes[mesh_id].cmd_triangles[i] = mem_stack_alloc(n_tris * triangle_length, stack);
                model->meshes[mesh_id].cmd_quads[i] = mem_stack_alloc(n_quads * quad_length, stack);
            }
        }
        else {
            for (int i = 0; i < 2; ++i) {
                model->meshes[mesh_id].cmd_triangles[i] = mem_dynamic_alloc(n_tris * triangle_length, MEM_CAT_MESH, path);
                model->meshes[mesh_id].cmd_quads[i] = mem_dynamic_alloc(n_quads * quad_length, MEM_CAT_MESH, path);
            }
        }

        const vertex_3d_t* verts = &vertex_data[mesh_descriptions[mesh_id].vertex_start];

        // precompute gpu commands
        size_t vtx_cursor = 0;
        for (size_t i = 0; i < n_tris; ++i) {
            precompute_tex_triangle(&model->meshes[mesh_id].cmd_triangles[0][i], &verts[vtx_cursor], tex_category);
            precompute_tex_triangle(&model->meshes[mesh_id].cmd_triangles[1][i], &verts[vtx_cursor], tex_category);
            vtx_cursor += 3;
        }
        for (size_t i = 0; i < n_quads; ++i) {
            precompute_tex_quad(&model->meshes[mesh_id].cmd_quads[0][i], &verts[vtx_cursor], tex_category);
            precompute_tex_quad(&model->meshes[mesh_id].cmd_quads[1][i], &verts[vtx_cursor], tex_category);
            vtx_cursor += 4;
        }

        // sort vertices by their position
        uint16_t* indices = mem_stack_alloc(n_verts * sizeof(uint16_t), STACK_TEMP);
        for (size_t i = 0; i < n_verts; ++i) {
            indices[i] = i;
        }
        int swaps = 0;
        do {
            swaps = 0;
            for (size_t i = 1; i < n_verts; ++i) {
                const aligned_position_t pos1 = {.x = verts[indices[i]].x, .y = verts[indices[i]].y, .z = verts[indices[i]].z, 0};
                const aligned_position_t pos0 = {.x = verts[indices[i-1]].x, .y = verts[indices[i-1]].y, .z = verts[indices[i-1]].z, 0};
                const uint64_t key1 = (((uint64_t)pos1.vz << 32) | pos1.vxy);
                const uint64_t key0 = (((uint64_t)pos0.vz << 32) | pos0.vxy);

                if (key0 > key1) {
                    uint16_t temp = indices[i];
                    indices[i] = indices[i - 1];
                    indices[i - 1] = temp;
                    swaps++;
                }
            }
        } while (swaps);

        // loop over each vertex in the sorted list
        if (on_stack)  {
            model->meshes[mesh_id].uniques = mem_stack_alloc(n_verts * sizeof(aligned_position_t), STACK_LEVEL);
            model->meshes[mesh_id].vertex_map = mem_stack_alloc(n_verts * sizeof(face_vertex_t), STACK_LEVEL);
        }
        else {
            model->meshes[mesh_id].uniques = mem_dynamic_alloc(n_verts * sizeof(aligned_position_t), MEM_CAT_MESH, path);
            model->meshes[mesh_id].vertex_map = mem_dynamic_alloc(n_verts * sizeof(face_vertex_t), MEM_CAT_MESH, path);
        }
        size_t unique_count = 0;
        uint64_t prev_key = 0xFFFFFFFF;
        size_t quad_start = (n_tris * 3);

        for (size_t i = 0; i < n_verts; ++i) {
            const int index = indices[i];

            face_vertex_t fv = {0, 0, 0, 0};

            const aligned_position_t pos = {.x = verts[index].x, .y = verts[index].y, .z = verts[index].z, 0};
            const uint64_t key = (((uint64_t)pos.vz << 32) | pos.vxy);

            if (key != prev_key) {
                prev_key = key;
                fv.fetch_new_vertex = 1;
                model->meshes[mesh_id].uniques[unique_count++] = pos;
            }

            if (index < (n_tris * 3)) {
                fv.type = 0;
                fv.vertex_index = index % 3;
                fv.face_index = index / 3;
            }
            else {
                fv.type = 1;
                fv.vertex_index = (index - quad_start) % 4;
                fv.face_index = (index - quad_start) / 4;
            }
            model->meshes[mesh_id].vertex_map[i] = fv;
        }
    }
#ifdef _DEBUG_VERBOSE
    printf("done with model %s\n", path);
#endif
    return model;
}

model_t* model_load_collision_debug(const char* path, int on_stack, stack_t stack) {
    (void)path;
    (void)on_stack;
    (void)stack;
    return NULL; // unimplemented on PS1
}

void precompute_tex_triangle(gpu_triangle_shaded_textured_t* cmd, const vertex_3d_t* vertices, texture_category_t tex_category) {
    const vertex_3d_t v0 = vertices[0];
    const vertex_3d_t v1 = vertices[1];
    const vertex_3d_t v2 = vertices[2];
    const texture_entry_t* entry = renderer_get_texture_entry(tex_category, (int)v0.tex_id);
    cmd->header.next = 0x00FFFFFF;
    cmd->header.length = 9;
    cmd->command_color0 = (gpu_cmd_gp0_polygon_t){
        .color               = (color24_t){v0.r >> 1, v0.g >> 1, v0.b >> 1},
        .ignore_vertex_color = 0,
        .semi_transparent    = 0,
        .textured            = 1,
        .quad                = 0,
        .gouraud_shaded      = 1,
        .gp0_type            = GPU_CMD_GP0_POLY,
    };
    cmd->color1 = (color24_x8_t){v1.r >> 1, v1.g >> 1, v1.b >> 1};
    cmd->color2 = (color24_x8_t){v2.r >> 1, v2.g >> 1, v2.b >> 1};
    cmd->position0 = (gpu_vertex_t){0, 0};
    cmd->position1 = (gpu_vertex_t){0, 0};
    cmd->position2 = (gpu_vertex_t){0, 0};
    cmd->uv0 = (gpu_uv_t){.u = (v0.u + entry->pool_offset_u), .v = (v0.v + entry->pool_offset_v), .clut = entry->clut};
    cmd->uv1 = (gpu_uv_t){.u = (v1.u + entry->pool_offset_u), .v = (v1.v + entry->pool_offset_v), .page = entry->tpage};
    cmd->uv2 = (gpu_uv_t){.u = (v2.u + entry->pool_offset_u), .v = (v2.v + entry->pool_offset_v), .sum_z = 0};
}

void precompute_tex_quad(gpu_quad_shaded_textured_t* cmd, const vertex_3d_t* vertices, texture_category_t tex_category) {
    const vertex_3d_t v0 = vertices[0];
    const vertex_3d_t v1 = vertices[1];
    const vertex_3d_t v2 = vertices[2];
    const vertex_3d_t v3 = vertices[3];
    const texture_entry_t* entry = renderer_get_texture_entry(tex_category, (int)v0.tex_id);
    cmd->header.next = 0x00FFFFFF;
    cmd->header.length = 12;
    cmd->command_color0 = (gpu_cmd_gp0_polygon_t){
        .color               = (color24_t){v0.r >> 1, v0.g >> 1, v0.b >> 1},
        .ignore_vertex_color = 0,
        .semi_transparent    = 0,
        .textured            = 1,
        .quad                = 1,
        .gouraud_shaded      = 1,
        .gp0_type            = GPU_CMD_GP0_POLY
    };
    cmd->color1 = (color24_x8_t){v1.r >> 1, v1.g >> 1, v1.b >> 1};
    cmd->color2 = (color24_x8_t){v2.r >> 1, v2.g >> 1, v2.b >> 1};
    cmd->color3 = (color24_x8_t){v3.r >> 1, v3.g >> 1, v3.b >> 1};
    cmd->position0 = (gpu_vertex_t){0, 0};
    cmd->position1 = (gpu_vertex_t){0, 0};
    cmd->position2 = (gpu_vertex_t){0, 0};
    cmd->position3 = (gpu_vertex_t){0, 0};
    cmd->uv0 = (gpu_uv_t){.u = (v0.u + entry->pool_offset_u), .v = (v0.v + entry->pool_offset_v), .clut = entry->clut};
    cmd->uv1 = (gpu_uv_t){.u = (v1.u + entry->pool_offset_u), .v = (v1.v + entry->pool_offset_v), .page = entry->tpage};
    cmd->uv2 = (gpu_uv_t){.u = (v2.u + entry->pool_offset_u), .v = (v2.v + entry->pool_offset_v), .sum_z = 0};
    cmd->uv3 = (gpu_uv_t){.u = (v3.u + entry->pool_offset_u), .v = (v3.v + entry->pool_offset_v), .pad = 0};
}
