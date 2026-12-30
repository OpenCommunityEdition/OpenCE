/* Decals are clipped in the posed mesh, but each resulting vertex is kept
as barycentric coordinates on its source triangle, not as a rigid position. */
#include "cseries.h"
#include "advanced_decal_geometry.h"
#include <string.h>

boolean advanced_decal_face_normal(real_point3d const points[3], real_vector3d *normal)
{
	real_vector3d ab, ac;
	real squared;

	vector_from_points3d(&points[0], &points[1], &ab);
	vector_from_points3d(&points[0], &points[2], &ac);
	cross_product3d(&ab, &ac, normal);
	squared = magnitude_squared3d(normal);
	if (!(squared > 1e-14f && valid_real(squared))) return FALSE;
	/* The model depth pass culls CCW triangles. As in structure culling,
	the outward normal is the negative cross product. Normalize without
	the world-distance epsilon, which would discard small triangles. */
	scale_vector3d(normal, -reciprocal_square_root(squared), normal);
	return TRUE;
}

boolean advanced_decal_ray_triangle(real_point3d const points[3], real_point3d const *origin,
	real_vector3d const *direction, real reach, real *distance, real_vector3d *normal)
{
	real_vector3d ab, ac, ap;
	real_point3d point;
	real facing, plane_distance, aa, bb, cc, da, dc, determinant, u, v;

	if (!advanced_decal_face_normal(points, normal)) return FALSE;
	facing = dot_product3d(normal, direction);
	if (!(facing < -0.00001f)) return FALSE;
	vector_from_points3d(origin, &points[0], &ap);
	plane_distance = dot_product3d(normal, &ap) / facing;
	if (!(plane_distance >= -reach && plane_distance <= reach)) return FALSE;
	point_from_line3d(origin, direction, plane_distance, &point);
	vector_from_points3d(&points[0], &points[1], &ab);
	vector_from_points3d(&points[0], &points[2], &ac);
	vector_from_points3d(&points[0], &point, &ap);
	aa = dot_product3d(&ab, &ab);
	bb = dot_product3d(&ab, &ac);
	cc = dot_product3d(&ac, &ac);
	da = dot_product3d(&ap, &ab);
	dc = dot_product3d(&ap, &ac);
	determinant = aa * cc - bb * bb;
	if (!(determinant > 0.00000000000001f)) return FALSE;
	u = (cc * da - bb * dc) / determinant;
	v = (aa * dc - bb * da) / determinant;
	if (!(u >= -0.0001f && v >= -0.0001f && u + v <= 1.0001f)) return FALSE;
	*distance = plane_distance;
	return TRUE;
}

/* Clip just as the texture rectangle is evaluated, interpolating the three
source weights at each new edge vertex. The resulting order stays the same
as the model's triangle winding. */
short advanced_decal_clip_triangle(real_point3d const points[3], real_matrix4x3 const *basis,
	real_rectangle2d const *extent, real depth, struct advanced_decal_clip_vertex *polygon)
{
	struct advanced_decal_clip_vertex buffers[2][ADVANCED_DECAL_POLYGON_VERTICES + 1];
	real bounds[6];
	short i, plane, count = 3, active = 0;

	if (!(extent->x1 > extent->x0 && extent->y1 > extent->y0 && depth > 0.f)) return 0;
	bounds[0] = extent->x0; bounds[1] = extent->x1;
	bounds[2] = extent->y0; bounds[3] = extent->y1;
	bounds[4] = -depth; bounds[5] = depth;
	memset(buffers, 0, sizeof(buffers));
	for (i = 0; i < 3; i++)
	{
		real_vector3d offset;
		vector_from_points3d(&basis->position, &points[i], &offset);
		buffers[0][i].coordinate[0] = dot_product3d(&offset, &basis->forward);
		buffers[0][i].coordinate[1] = dot_product3d(&offset, &basis->left);
		buffers[0][i].coordinate[2] = dot_product3d(&offset, &basis->up);
		buffers[0][i].barycentric[i] = 1.f;
	}
	for (plane = 0; plane < 6 && count >= 3; plane++)
	{
		short axis = plane / 2, next_count = 0;
		real sign = plane & 1 ? -1.f : 1.f;
		struct advanced_decal_clip_vertex *input = buffers[active], *output = buffers[active ^ 1];
		for (i = 0; i < count; i++)
		{
			struct advanced_decal_clip_vertex const *a = &input[(i + count - 1) % count], *b = &input[i];
			real da = sign * (a->coordinate[axis] - bounds[plane]);
			real db = sign * (b->coordinate[axis] - bounds[plane]);
			boolean inside_a = da >= 0.f, inside_b = db >= 0.f;
			if (inside_a != inside_b && da != 0.f && db != 0.f)
			{
				real t = da / (da - db);
				short j;
				struct advanced_decal_clip_vertex *out;
				if (next_count >= ADVANCED_DECAL_POLYGON_VERTICES + 1) return 0;
				out = &output[next_count++];
				for (j = 0; j < 3; j++)
				{
					out->coordinate[j] = a->coordinate[j] + t * (b->coordinate[j] - a->coordinate[j]);
					out->barycentric[j] = a->barycentric[j] + t * (b->barycentric[j] - a->barycentric[j]);
				}
				out->coordinate[axis] = bounds[plane];
			}
			if (inside_b)
			{
				if (next_count >= ADVANCED_DECAL_POLYGON_VERTICES + 1) return 0;
				output[next_count++] = *b;
			}
		}
		active ^= 1;
		count = next_count;
	}
	if (count < 3 || count > ADVANCED_DECAL_POLYGON_VERTICES) return 0;
	{
		real area = 0.f;
		for (i = 0; i < count; i++)
		{
			struct advanced_decal_clip_vertex const *a = &buffers[active][i], *b = &buffers[active][(i + 1) % count];
			area += a->coordinate[0] * b->coordinate[1] - a->coordinate[1] * b->coordinate[0];
		}
		if (!(area > 0.000000001f || area < -0.000000001f)) return 0;
	}
	memcpy(polygon, buffers[active], count * sizeof(*polygon));
	return count;
}

void advanced_decal_barycentric_point(real_point3d const points[3], real const barycentric[3], real_point3d *point)
{
	point->x = points[0].x * barycentric[0] + points[1].x * barycentric[1] + points[2].x * barycentric[2];
	point->y = points[0].y * barycentric[0] + points[1].y * barycentric[1] + points[2].y * barycentric[2];
	point->z = points[0].z * barycentric[0] + points[1].z * barycentric[1] + points[2].z * barycentric[2];
}

boolean advanced_decal_skin_point(real_point3d const *position, byte const nodes[2], real weight,
	real_matrix4x3 const *matrices, short node_count, real_point3d *point)
{
	real_point3d a, b;
	if (!valid_real(weight) || weight < 0.f || weight > 1.f) return FALSE;
	if (weight != 0.f && !VALID_INDEX(nodes[0], node_count)) return FALSE;
	if (weight != 1.f && !VALID_INDEX(nodes[1], node_count)) return FALSE;
	if (weight == 0.f) matrix4x3_transform_point(&matrices[nodes[1]], position, point);
	else if (weight == 1.f) matrix4x3_transform_point(&matrices[nodes[0]], position, point);
	else
	{
		matrix4x3_transform_point(&matrices[nodes[0]], position, &a);
		matrix4x3_transform_point(&matrices[nodes[1]], position, &b);
		point->x = a.x * weight + b.x * (1.f - weight);
		point->y = a.y * weight + b.y * (1.f - weight);
		point->z = a.z * weight + b.z * (1.f - weight);
	}
	return valid_real(point->x) && valid_real(point->y) && valid_real(point->z);
}
