#include "mesh.h"
#include "renderer.h"
#include "../mesh.h"
#include "../renderer.h"
#include "../memory.h"
#include "../common.h"
#include "../file.h"

#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

void precompute_tex_triangle(POLY_GT3* prim, const vertex_3d_t* vertices, texture_category_t tex_category);
void precompute_tex_quad(POLY_GT4* prim, const vertex_3d_t* vertices, texture_category_t tex_category);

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
        const size_t n_tris = model->meshes[mesh_id].n_triangles;
        const size_t n_quads = model->meshes[mesh_id].n_quads;
        const size_t n_verts = (n_tris * 3) + (n_quads * 4);
        const size_t triangle_length = 9; // 3x color position uv
        const size_t quad_length = 12; // 4x color position uv

        if (on_stack) {
            for (int i = 0; i < 2; ++i) {
                model->meshes[mesh_id].tex_tris[i] = mem_stack_alloc(n_tris * triangle_length, stack);
                model->meshes[mesh_id].tex_quads[i] = mem_stack_alloc(n_quads * quad_length, stack);
            }
            model->meshes[mesh_id].vtx_pos_and_size = mem_stack_alloc(n_verts * sizeof(aligned_position_t), stack);
        }
        else {
            for (int i = 0; i < 2; ++i) {
                model->meshes[mesh_id].tex_tris[i] = mem_dynamic_alloc(n_tris * sizeof(POLY_GT3), MEM_CAT_MESH, path);
                model->meshes[mesh_id].tex_quads[i] = mem_dynamic_alloc(n_quads * sizeof(POLY_GT4), MEM_CAT_MESH, path);
            }
            model->meshes[mesh_id].vtx_pos_and_size = mem_dynamic_alloc(n_verts * sizeof(aligned_position_t), MEM_CAT_MESH, path);
        }

        // Find unique vertices to save on GTE transformations later
        const vertex_3d_t* verts = &vertex_data[mesh_descriptions[mesh_id].vertex_start];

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
        aligned_position_t* uniques = NULL;
        face_vertex_t* vertex_map = NULL;
        if (on_stack)  {
            uniques = mem_stack_alloc(n_verts * sizeof(aligned_position_t), STACK_LEVEL);
            vertex_map = mem_stack_alloc(n_verts * sizeof(face_vertex_t), STACK_LEVEL);
        }
        else {
            uniques = mem_dynamic_alloc(n_verts * sizeof(aligned_position_t), MEM_CAT_MESH, path);
            vertex_map = mem_dynamic_alloc(n_verts * sizeof(face_vertex_t), MEM_CAT_MESH, path);
        }
        size_t unique_count = 0;
        uint64_t prev_key = 0xFFFFFFFF;
        size_t quad_start = (n_tris * 3);

        for (size_t i = 0; i < n_verts; ++i) {
            const int index = indices[i];

            face_vertex_t fv = {0, 0, 0, 0};

            const aligned_position_t pos = {.x = verts[index].x, .y = verts[index].y, .z = verts[index].z, 0};
            const uint64_t key = ((pos.vz << 32) | pos.vxy);

            if (key != prev_key) {
                prev_key = key;
                fv.fetch_new_vertex = 1;
                uniques[unique_count++] = pos;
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
            vertex_map[i] = fv;
        }

        printf("vertex map\n");
        size_t unique_cursor = 0;
        for (size_t i = 0; i < n_verts; ++i) {
            if (vertex_map[i].fetch_new_vertex) ++unique_cursor;
            const aligned_position_t* unique = &uniques[unique_cursor - 1];
            printf("%i = {face %i, vtx %i, %s, %s} = {%i, %i, %i} -- {%i, %i, %i}",
                i,
                vertex_map[i].face_index,
                vertex_map[i].vertex_index,
                vertex_map[i].type?"quad":"tri",
                vertex_map[i].fetch_new_vertex?"new":"reuse",
                unique->x, unique->y, unique->z,
                verts[vertex_map[i].type * (n_tris * 3) + (vertex_map[i].face_index * (3 + vertex_map[i].type)) +  vertex_map[i].vertex_index].x,
                verts[vertex_map[i].type * (n_tris * 3) + (vertex_map[i].face_index * (3 + vertex_map[i].type)) +  vertex_map[i].vertex_index].y,
                verts[vertex_map[i].type * (n_tris * 3) + (vertex_map[i].face_index * (3 + vertex_map[i].type)) +  vertex_map[i].vertex_index].z
            );
            if (verts[vertex_map[i].type * (n_tris * 3) + (vertex_map[i].face_index * (3 + vertex_map[i].type)) +  vertex_map[i].vertex_index].x != unique->x) {
                printf(" -- x mismatch");
            }
            if (verts[vertex_map[i].type * (n_tris * 3) + (vertex_map[i].face_index * (3 + vertex_map[i].type)) +  vertex_map[i].vertex_index].y != unique->y) {
                printf(" -- y mismatch");
            }
            if (verts[vertex_map[i].type * (n_tris * 3) + (vertex_map[i].face_index * (3 + vertex_map[i].type)) +  vertex_map[i].vertex_index].z != unique->z) {
                printf(" -- z mismatch");
            }
            printf("\n");
        }

        // if the vertex is different from the previous (or if it's the first vertex), set fetch_new_vertex=1
        // to reuse the previous vertex's transformation, fetch_new_vertex=0
        // index can be directly converted into face index and vertex index
        // have the first entry with fetch_new_vertex=1, then a bunch of fetch_new_vertex=0 that reuse the same vertex, and then fetch_new_vertex=1 once more for the next unique vertex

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

void precompute_tex_triangle(POLY_GT3* prim, const vertex_3d_t* vertices, texture_category_t tex_category) {
    const vertex_3d_t v0 = vertices[0];
    const vertex_3d_t v1 = vertices[1];
    const vertex_3d_t v2 = vertices[2];
    const texture_entry_t* entry = renderer_get_texture_entry(tex_category, (int)v0.tex_id);

    setPolyGT3(prim);
    setRGB0(prim, v0.r >> 1, v0.g >> 1, v0.b >> 1);
    setRGB1(prim, v1.r >> 1, v1.g >> 1, v1.b >> 1);
    setRGB2(prim, v2.r >> 1, v2.g >> 1, v2.b >> 1);

    setUV3(prim,
        (v0.u + entry->pool_offset_u), (v0.v + entry->pool_offset_v),
        (v1.u + entry->pool_offset_u), (v1.v + entry->pool_offset_v),
        (v2.u + entry->pool_offset_u), (v2.v + entry->pool_offset_v)
    );

    prim->clut = entry->clut; // note: when rendering, offset the Y coordinate by clut_fade for the distance fog effect
    prim->tpage = entry->tpage;
}

void precompute_tex_quad(POLY_GT4* prim, const vertex_3d_t* vertices, texture_category_t tex_category) {
    const vertex_3d_t v0 = vertices[0];
    const vertex_3d_t v1 = vertices[1];
    const vertex_3d_t v2 = vertices[2];
    const vertex_3d_t v3 = vertices[3];
    const texture_entry_t* entry = renderer_get_texture_entry(tex_category, (int)v0.tex_id);

    setPolyGT4(prim);
    setRGB0(prim, v0.r >> 1, v0.g >> 1, v0.b >> 1);
    setRGB1(prim, v1.r >> 1, v1.g >> 1, v1.b >> 1);
    setRGB2(prim, v2.r >> 1, v2.g >> 1, v2.b >> 1);
    setRGB3(prim, v3.r >> 1, v3.g >> 1, v3.b >> 1);

    setUV4(prim,
        (v0.u + entry->pool_offset_u), (v0.v + entry->pool_offset_v),
        (v1.u + entry->pool_offset_u), (v1.v + entry->pool_offset_v),
        (v2.u + entry->pool_offset_u), (v2.v + entry->pool_offset_v),
        (v3.u + entry->pool_offset_u), (v3.v + entry->pool_offset_v)
    );

    prim->clut = entry->clut; // note: when rendering, offset the Y coordinate by clut_fade for the distance fog effect
    prim->tpage = entry->tpage;
}
