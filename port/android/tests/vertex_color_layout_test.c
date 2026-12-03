#define _CRT_SECURE_NO_WARNINGS
/* One instruction program, alternating declarations, in either draw order. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned int GLuint;
typedef int BOOL;
#define GL_VERTEX_SHADER 1
struct vertex_shader_object;
struct { const char *dump_shaders; } debug_settings;
static unsigned int compiled;
static unsigned long shader_colors[16];
static void *device_record_new(size_t bytes) { return calloc(1, bytes); }
static char *nv2a_vertex_shader_to_glsl(void *instructions, unsigned long count,
    unsigned long packed, unsigned long colors, void *lighting)
{
    char *text = calloc(1, 32);
    sprintf(text, "%lu", colors);
    return text;
}
static GLuint xgpu_compile_shader(int type, char *source, const char *label)
{
    shader_colors[++compiled] = strtoul(source, NULL, 10);
    return compiled;
}
static void shader_hash_set(GLuint shader, const char *source) {}
#include "vertex_color_layout.inc"

int main(void)
{
    int first;
    for (first = 0; first <= 1; first++)
    {
        struct vertex_shader_object program = {0};
        struct vertex_shader_layout *layouts[2];
        GLuint shaders[2];
        int draw;
        for (draw = 0; draw < 2; draw++)
        {
            unsigned long color = first ^ draw;
            layouts[draw] = vertex_shader_layout_get(&program, 0, color);
            shaders[draw] = vertex_shader_get(&program, layouts[draw], 0);
            assert(shader_colors[shaders[draw]] == color);
        }
        assert(shaders[0] != shaders[1]);
        assert(vertex_shader_get(&program, vertex_shader_layout_get(&program, 0, first), 0) == shaders[0]);
        assert(vertex_shader_get(&program, layouts[0], 1) != shaders[0]);
        assert(vertex_shader_layout_get(&program, 1, first) != layouts[0]);
    }
    return 0;
}
