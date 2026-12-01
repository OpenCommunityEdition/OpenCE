/*
MODEL_GEOMETRY_TYPES.H

Xbox model geometry, part and shader reference tag structures shared by the
port's game units. The decompiled source defines these file-locally in
source/models/models.c and source/rasterizer/rasterizer.c rather than in a
public header.
*/

#ifndef __HALO_PORT_MODEL_GEOMETRY_TYPES_H
#define __HALO_PORT_MODEL_GEOMETRY_TYPES_H

#include "cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_geometry.h"
#include "tag_files/tag_groups.h"

enum
{
	_model_geometry_part_stripped_bit = 0,
	_model_geometry_part_local_nodes_bit,
};

struct model_shader_reference
{
	struct tag_reference shader;
	short permutation_index;
	word pad;
	long unused[3];
};

struct model_geometry
{
	byte reserved[0x24];
	struct tag_block parts;
};

struct model_geometry_part
{
	unsigned long flags;
	short shader_index;
	char previous_part_index;
	char next_part_index;
	short centroid_primary_node_index;
	short centroid_secondary_node_index;
	real centroid_primary_node_weight;
	real centroid_secondary_node_weight;
	real_point3d centroid;
	struct tag_block uncompressed_vertices;
	struct tag_block compressed_vertices;
	struct tag_block triangles;
	struct triangle_buffer triangle_buffer;
	struct vertex_buffer vertex_buffer;
};

typedef char verify_port_model_shader_reference_size[sizeof(struct model_shader_reference) == 0x20 ? 1 : -1];
typedef char verify_port_model_geometry_size[sizeof(struct model_geometry) == 0x30 ? 1 : -1];
typedef char verify_port_model_geometry_part_size[sizeof(struct model_geometry_part) == 0x68 ? 1 : -1];

#endif
