/* Each glow requests one buffer of four vertices per sprite. */
#include "harness.h"
#include "capacity.inc"

struct dynamic_vertex_group { long vertex_count, maximum_vertex_count; };
struct dynamic_vertex_buffer { long type, vertex_start_index, vertex_count; };
static struct
{
	struct dynamic_vertex_group groups[1];
	struct dynamic_vertex_buffer buffers[RASTERIZER_MAXIMUM_DYNAMIC_VERTEX_BUFFERS];
	long buffer_count;
} dynamic_vertices;

static struct { int statistics_mode; } rasterizer_debug_options;
static struct { long dynamic_vertex_count, dynamic_vertex_buffer_count; } rasterizer_frame_statistics;
static boolean dynamic_vertices_overflow_warning;
#define _rasterizer_stats_geometry 1
#define rasterizer_geometry_get_vertex_size(type) 24
#define error(...) ((void)0)
#include "allocate.inc"

int main(void)
{
	long index, buffer;
	long vertices = 4 * HALO_PORT_MAXIMUM_PARTICLES;

	dynamic_vertices.groups[0].maximum_vertex_count = RASTERIZER_MAXIMUM_DYNAMIC_UNLIT_VERTICES;
	CHECK(_rasterizer_dynamic_vertices_new(0, vertices) != NONE, "ordinary particles refused");
	for (index = 0; index < 128 * 2; index++)
	{
		buffer = _rasterizer_dynamic_vertices_new(0, 4 * 64);
		CHECK(buffer != NONE, "glow %ld refused", index);
		CHECK(dynamic_vertices.buffers[buffer].vertex_start_index == vertices, "wrong start at glow %ld", index);
		vertices += 4 * 64;
	}
	CHECK(_rasterizer_dynamic_vertices_new(0, 4) == NONE, "allocated beyond the buffer");
	return 0;
}
