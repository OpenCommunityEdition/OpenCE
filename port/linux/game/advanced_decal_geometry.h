#ifndef ADVANCED_DECAL_GEOMETRY_H
#define ADVANCED_DECAL_GEOMETRY_H

#include "math/real_math.h"

/* A triangle clipped to six planes can have at most nine vertices. */
enum { ADVANCED_DECAL_POLYGON_VERTICES = 9 };

struct advanced_decal_clip_vertex
{
	real coordinate[3]; /* in the projection basis */
	real barycentric[3];
};

boolean advanced_decal_face_normal(real_point3d const points[3], real_vector3d *normal);
boolean advanced_decal_ray_triangle(real_point3d const points[3], real_point3d const *origin,
	real_vector3d const *direction, real reach, real *distance, real_vector3d *normal);
short advanced_decal_clip_triangle(real_point3d const points[3], real_matrix4x3 const *basis,
	real_rectangle2d const *extent, real depth, struct advanced_decal_clip_vertex *polygon);
void advanced_decal_barycentric_point(real_point3d const points[3], real const barycentric[3], real_point3d *point);
boolean advanced_decal_skin_point(real_point3d const *position, byte const nodes[2], real weight,
	real_matrix4x3 const *matrices, short node_count, real_point3d *point);

#endif
