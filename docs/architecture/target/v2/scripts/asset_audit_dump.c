/* Prints what an FBX file holds, as the engine's loader sees it, as one JSON object (asset_number_audit.py builds and
 * runs this). The load options are those of engine/modules/model/src/adapters/ufbx/UfbxImport.cpp, so a number here is
 * the number the game gets. "raw" is the same file loaded with no conversion: what the author wrote in it. */
#ifndef BETWEEN
#define BETWEEN 0.0
#endif
#include "ufbx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_text(const char *s, size_t n) {
    putchar('"');
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') printf("\\%c", c);
        else if (c < 0x20) printf("\\u%04x", c);
        else putchar(c);
    }
    putchar('"');
}
static void put_str(ufbx_string s) { put_text(s.data, s.length); }
static void put3(ufbx_vec3 v) { printf("[%.9g,%.9g,%.9g]", v.x, v.y, v.z); }
static void put4(ufbx_quat q) { printf("[%.9g,%.9g,%.9g,%.9g]", q.x, q.y, q.z, q.w); }
static void put_transform(ufbx_transform t) {
    printf("{\"t\":"); put3(t.translation); printf(",\"r\":"); put4(t.rotation); printf(",\"s\":"); put3(t.scale); printf("}");
}

static ufbx_scene *load(const void *data, size_t size, bool engine) {
    ufbx_load_opts opts = {0};
    if (engine) {
        opts.target_axes = ufbx_axes_left_handed_y_up;
        opts.handedness_conversion_axis = UFBX_MIRROR_AXIS_Z;
#ifdef FRONT_AHEAD /* the reading proposed instead: a file's front comes out as +Z */
        opts.target_axes.right = UFBX_COORDINATE_AXIS_NEGATIVE_X;
        opts.target_axes.up = UFBX_COORDINATE_AXIS_POSITIVE_Y;
        opts.target_axes.front = UFBX_COORDINATE_AXIS_POSITIVE_Z;
        opts.handedness_conversion_axis = UFBX_MIRROR_AXIS_X;
#endif
        opts.handedness_conversion_retain_winding = true;
        opts.target_unit_meters = 1.0;
        opts.space_conversion = UFBX_SPACE_CONVERSION_MODIFY_GEOMETRY;
        opts.geometry_transform_handling = UFBX_GEOMETRY_TRANSFORM_HANDLING_MODIFY_GEOMETRY;
        opts.inherit_mode_handling = UFBX_INHERIT_MODE_HANDLING_HELPER_NODES;
        opts.generate_missing_normals = true;
    }
    opts.load_external_files = false;
    ufbx_error error;
    ufbx_scene *scene = ufbx_load_memory(data, size, &opts, &error);
    if (!scene) { fprintf(stderr, "load failed: %s\n", error.description.data); exit(1); }
    return scene;
}

static void put_nodes(const ufbx_scene *scene) {
    printf("[");
    for (size_t i = 0; i < scene->nodes.count; i++) {
        const ufbx_node *n = scene->nodes.data[i];
        printf("%s{\"id\":%u,\"name\":", i ? "," : "", n->typed_id);
        put_str(n->name);
        printf(",\"parent\":%d,\"root\":%s,\"kind\":\"%s\",\"visible\":%s,\"local\":", n->parent ? (int)n->parent->typed_id : -1,
               n->is_root ? "true" : "false", n->bone ? "bone" : n->mesh ? "mesh" : n->camera ? "camera" : n->light ? "light" : "empty",
               n->visible ? "true" : "false");
        put_transform(n->local_transform);
        printf("}");
    }
    printf("]");
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    bool with_keys = argc > 2 && strcmp(argv[2], "--keys") == 0;
    const char *only = with_keys && argc > 3 ? argv[3] : NULL; /* the keys of this clip only */
    bool with_vertices = argc > 2 && strcmp(argv[2], "--vertices") == 0;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END);
    size_t size = (size_t)ftell(f);
    rewind(f);
    char *data = malloc(size);
    if (fread(data, 1, size, f) != size) return 2;
    fclose(f);

    ufbx_scene *raw = load(data, size, false);
    printf("{\"raw\":{\"unit_metres\":%.9g,\"up\":%d,\"front\":%d,\"right\":%d,\"creator\":", raw->settings.unit_meters,
           (int)raw->settings.axes.up, (int)raw->settings.axes.front, (int)raw->settings.axes.right);
    put_str(raw->metadata.creator);
    printf(",\"nodes\":"); put_nodes(raw); printf("}");
    ufbx_free_scene(raw);

    ufbx_scene *scene = load(data, size, true);
    printf(",\"nodes\":"); put_nodes(scene);

    /* Every vertex at rest in model space, skinned as render skins it: the bounds of each mesh node. */
    printf(",\"meshes\":[");
    bool first = true;
    for (size_t i = 0; i < scene->nodes.count; i++) {
        const ufbx_node *n = scene->nodes.data[i];
        const ufbx_mesh *m = n->mesh;
        if (!m) continue;
        const ufbx_skin_deformer *skin = m->skin_deformers.count ? m->skin_deformers.data[0] : NULL;
        ufbx_vec3 lo = {{INFINITY, INFINITY, INFINITY}}, hi = {{-INFINITY, -INFINITY, -INFINITY}};
        printf("%s{\"node\":%u,\"vertices\":%zu,\"triangles\":%zu,\"skin\":%zu,\"joints\":[", first ? "" : ",", n->typed_id, m->num_vertices,
               m->num_triangles, m->skin_deformers.count);
        first = false;
        for (size_t c = 0; skin && c < skin->clusters.count; c++) {
            printf("%s%d", c ? "," : "", skin->clusters.data[c]->bone_node ? (int)skin->clusters.data[c]->bone_node->typed_id : -1);
        }
        printf("],\"materials\":[");
        for (size_t c = 0; c < m->materials.count; c++) { if (c) printf(","); put_str(m->materials.data[c]->name); }
        printf("]");
        if (with_vertices) printf(",\"points\":[");
        for (size_t v = 0; v < m->num_vertices; v++) {
            ufbx_matrix to = n->geometry_to_world;
            if (skin) to = ufbx_get_skin_vertex_matrix(skin, v, &to);
            ufbx_vec3 p = ufbx_transform_position(&to, m->vertices.data[v]);
            for (int a = 0; a < 3; a++) { if (p.v[a] < lo.v[a]) lo.v[a] = p.v[a]; if (p.v[a] > hi.v[a]) hi.v[a] = p.v[a]; }
            if (with_vertices) {
                /* the joint that holds most of the vertex */
                int joint = (int)n->typed_id;
                if (skin && skin->vertices.data[v].num_weights) {
                    const ufbx_skin_cluster *cl = skin->clusters.data[skin->weights.data[skin->vertices.data[v].weight_begin].cluster_index];
                    if (cl->bone_node) joint = (int)cl->bone_node->typed_id;
                }
                /* ... and every joint that holds it, with its share */
                printf("%s[%.7g,%.7g,%.7g,%d,[", v ? "," : "", p.x, p.y, p.z, joint);
                if (skin) {
                    const ufbx_skin_vertex held = skin->vertices.data[v];
                    for (size_t w = 0; w < held.num_weights; w++) {
                        const ufbx_skin_weight weight = skin->weights.data[held.weight_begin + w];
                        const ufbx_node *bone = skin->clusters.data[weight.cluster_index]->bone_node;
                        printf("%s[%d,%.6g]", w ? "," : "", bone ? (int)bone->typed_id : -1, weight.weight);
                    }
                }
                printf("]]");
            }
        }
        if (with_vertices) {
            /* each corner of each face: its vertex, its texture coordinate and its normal in model space */
            ufbx_matrix normals = ufbx_matrix_for_normals(&n->geometry_to_world);
            printf("],\"faces\":[");
            for (size_t c = 0; c < m->num_faces; c++) printf("%s%u", c ? "," : "", m->faces.data[c].num_indices);
            printf("],\"corners\":[");
            for (size_t c = 0; c < m->num_indices; c++) {
                ufbx_vec2 uv = m->vertex_uv.exists ? ufbx_get_vertex_vec2(&m->vertex_uv, c) : ufbx_zero_vec2;
                ufbx_vec3 to = m->vertex_normal.exists ? ufbx_get_vertex_vec3(&m->vertex_normal, c) : ufbx_zero_vec3;
                to = ufbx_vec3_normalize(ufbx_transform_direction(&normals, to));
                printf("%s[%u,%.6g,%.6g,%.5g,%.5g,%.5g]", c ? "," : "", m->vertex_indices.data[c], uv.x, uv.y, to.x, to.y, to.z);
            }
            printf("]");
        }
        printf(",\"lo\":"); put3(lo); printf(",\"hi\":"); put3(hi); printf("}");
    }

    /* Pictures kept inside the file, whether or not a texture uses them. */
    size_t inside = 0;
    for (size_t i = 0; i < scene->videos.count; i++) inside += scene->videos.data[i]->content.size > 0;
    /* The one picture of each material that the engine's loader takes (UfbxImport.cpp, ReadMaterials). */
    printf("],\"base_colors\":[");
    for (size_t i = 0; i < scene->materials.count; i++) {
        const ufbx_material *m = scene->materials.data[i];
        const ufbx_material_map *c = m->fbx.diffuse_color.has_value ? &m->fbx.diffuse_color : &m->pbr.base_color;
        const ufbx_texture *t = c->texture;
        if (i) printf(",");
        printf("["); put_str(m->name); printf(",");
        if (t) put_str(t->relative_filename.length ? t->relative_filename : t->filename); else printf("null");
        printf("]");
    }
    printf("],\"pictures_inside\":%zu,\"textures\":[", inside);
    for (size_t i = 0; i < scene->textures.count; i++) {
        const ufbx_texture *t = scene->textures.data[i];
        printf("%s{\"name\":", i ? "," : ""); put_str(t->name);
        printf(",\"file\":"); put_str(t->absolute_filename);
        printf(",\"relative\":"); put_str(t->relative_filename);
        printf(",\"embedded\":%zu}", t->content.size);
    }

    /* The clips, baked at 60 keys a second as the engine does. Keys on request only. */
    printf("],\"clips\":[");
    for (size_t i = 0; i < scene->anim_stacks.count; i++) {
        const ufbx_anim_stack *stack = scene->anim_stacks.data[i];
        ufbx_bake_opts opts = {0};
        opts.trim_start_time = true;
        opts.resample_rate = 60.0;
        ufbx_error error;
        ufbx_baked_anim *baked = ufbx_bake_anim(scene, stack->anim, &opts, &error);
        if (!baked) { fprintf(stderr, "bake failed: %s\n", error.description.data); return 1; }
        printf("%s{\"name\":", i ? "," : ""); put_str(stack->name);
        printf(",\"seconds\":%.9g,\"nodes\":%zu,\"tracks\":[", baked->playback_duration, baked->nodes.count);
        for (size_t b = 0; b < baked->nodes.count; b++) printf("%s%u", b ? "," : "", baked->nodes.data[b].typed_id);
        printf("]");
        if (with_keys && (!only || strcmp(only, stack->name.data) == 0)) {
            /* The model-space position of every node, and its rotation and scale, on every 60th of a second. */
            size_t frames = (size_t)floor(baked->playback_duration * 60.0 - BETWEEN + 1e-6) + 1;
            ufbx_transform *local = malloc(sizeof(ufbx_transform) * scene->nodes.count);
            ufbx_matrix *world = malloc(sizeof(ufbx_matrix) * scene->nodes.count);
            printf(",\"frames\":[");
            for (size_t k = 0; k < frames; k++) {
                double at = ((double)k + BETWEEN) / 60.0; /* -DBETWEEN=0.5: halfway to the next one */
                for (size_t n = 0; n < scene->nodes.count; n++) local[n] = scene->nodes.data[n]->local_transform;
                for (size_t b = 0; b < baked->nodes.count; b++) {
                    const ufbx_baked_node *bn = &baked->nodes.data[b];
                    local[bn->typed_id].translation = ufbx_evaluate_baked_vec3(bn->translation_keys, at);
                    local[bn->typed_id].rotation = ufbx_evaluate_baked_quat(bn->rotation_keys, at);
                    local[bn->typed_id].scale = ufbx_evaluate_baked_vec3(bn->scale_keys, at);
                }
                printf("%s[", k ? "," : "");
                for (size_t n = 0; n < scene->nodes.count; n++) {
                    ufbx_matrix m = ufbx_transform_to_matrix(&local[n]);
                    const ufbx_node *parent = scene->nodes.data[n]->parent;
                    world[n] = parent ? ufbx_matrix_mul(&world[parent->typed_id], &m) : m;
                    printf("%s[", n ? "," : "");
                    for (int e = 0; e < 12; e++) printf("%s%.8g", e ? "," : "", world[n].v[e]);
                    printf("]");
                }
                printf("]");
            }
            printf("]");
            free(local);
            free(world);
        }
        printf("}");
        ufbx_free_baked_anim(baked);
    }
    printf("]}\n");
    ufbx_free_scene(scene);
    free(data);
    return 0;
}
