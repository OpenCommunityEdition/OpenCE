/*
CUSTOM_EDITION_COLLISION.INL

Custom Edition collision models can have two surfaces whose first edges
belong to each other. Both rings close either way. The planes and the
bsp2d references distinguish transposed starts from transposed owners.
*/

/* The complete ring of owner, starting where the other surface points.
   The plane must agree with the direct bsp2d reference the game uses. */
static boolean custom_edition_collision_ring(
	struct collision_bsp const *bsp,
	long owner,
	long start,
	real_point3d const **points,
	short *count)
{
	struct collision_edge const *edges = bsp->edges.address;
	struct collision_vertex const *vertices = bsp->vertices.address;
	struct collision_surface const *surfaces = bsp->surfaces.address;
	struct bsp2d_reference const *references = bsp->bsp2d_references.address;
	long edge_index = start;
	long first_vertex = NONE;
	long last_vertex = NONE;
	long owned = 0;
	long i;
	boolean referenced = FALSE;

	if ((surfaces[owner].plane_designator & LONG_MAX) >= bsp->bsp3d.planes.count)
		return FALSE;
	for (i = 0; i < bsp->bsp2d_references.count; i++)
	{
		boolean same_surface = references[i].root_index == (LONG_MIN | owner);
		boolean same_plane = references[i].plane_designator == surfaces[owner].plane_designator;

		if (same_surface != same_plane)
			return FALSE;
		if (same_surface)
			referenced = TRUE;
	}
	if (!referenced)
		return FALSE;
	for (i = 0; i < bsp->edges.count; i++)
	{
		if (edges[i].surface_indices[0] == owner)
			owned++;
		if (edges[i].surface_indices[1] == owner)
			owned++;
	}
	if (owned < 3 || owned > MAXIMUM_EDGES_PER_COLLISION_SURFACE)
		return FALSE;
	*count = 0;
	do
	{
		struct collision_edge const *edge;
		boolean reverse;
		long vertex;

		if (!VALID_INDEX(edge_index, bsp->edges.count) || *count >= owned)
			return FALSE;
		edge = &edges[edge_index];
		reverse = edge->surface_indices[1] == owner;
		if (edge->surface_indices[reverse] != owner || edge->surface_indices[!reverse] == owner)
			return FALSE;
		vertex = edge->vertex_indices[reverse];
		if (!VALID_INDEX(vertex, bsp->vertices.count))
			return FALSE;
		if (!*count)
			first_vertex = vertex;
		else if (vertex != last_vertex)
			return FALSE;
		points[(*count)++] = &vertices[vertex].point;
		last_vertex = edge->vertex_indices[!reverse];
		edge_index = edge->edge_indices[reverse];
	}
	while (edge_index != start);
	return *count == owned && last_vertex == first_vertex;
}

/* Use the collision pill test's plane tolerance. The winding matters:
   collision_surface_test_point rejects a point outside any one edge. */
static boolean custom_edition_ring_on_plane(
	struct collision_bsp const *bsp,
	long designator,
	real_point3d const **points,
	short count)
{
	real_plane3d const *plane = (real_plane3d const *)bsp->bsp3d.planes.address + (designator & LONG_MAX);
	real length_squared = dot_product3d(&plane->n, &plane->n);
	short i;

	if (!(length_squared > 0.999f && length_squared < 1.001f))
		return FALSE;
	for (i = 0; i < count; i++)
	{
		real distance = plane3d_distance_to_point(plane, points[i]);
		real_vector3d edge;
		short next = (i + 1) % count;
		short j;

		if (!(distance >= -1.f / 4096.f && distance <= 1.f / 4096.f))
			return FALSE;
		vector_from_points3d(points[i], points[next], &edge);
		for (j = 0; j < count; j++)
		{
			real_vector3d offset;
			real side;

			if (j == i || j == next)
				continue;
			vector_from_points3d(points[i], points[j], &offset);
			side = triple_product3d(&edge, &offset, &plane->n);
			if (designator < 0)
				side = -side;
			if (!(side > 0.f && side <= REAL_MAX))
				return FALSE;
		}
	}
	return TRUE;
}

/* Leave every other case to collision_surfaces_check, including a pair
   for which there is no unique answer. Change nothing until both rings
   have been checked against both planes. */
static boolean custom_edition_collision_prepare(
	struct tag_validation *validation,
	void *base)
{
	struct collision_bsp *bsp = base;
	struct collision_surface *surfaces = bsp->surfaces.address;
	struct collision_edge *edges = bsp->edges.address;
	long pair[2];
	short found = 0;
	short i;
	long index;
	boolean swap_owners = FALSE;

	if (bsp->bsp2d.nodes.count)
		return TRUE;
	for (index = 0; index < bsp->surfaces.count; index++)
	{
		long start = surfaces[index].first_edge_index;

		if (!VALID_INDEX(start, bsp->edges.count))
			return TRUE;
		if (edges[start].surface_indices[0] != index && edges[start].surface_indices[1] != index)
		{
			if (found == 2)
				return TRUE;
			pair[found++] = index;
		}
	}
	if (found != 2)
		return TRUE;
	for (i = 0; i < 2; i++)
	{
		real_point3d const *points[MAXIMUM_EDGES_PER_COLLISION_SURFACE];
		long plane = surfaces[pair[i]].plane_designator;
		long other = surfaces[pair[!i]].plane_designator;
		short count;
		boolean matches;

		if ((plane & LONG_MAX) >= bsp->bsp3d.planes.count ||
			!custom_edition_collision_ring(bsp, pair[!i], surfaces[pair[i]].first_edge_index, points, &count))
			return TRUE;
		matches = custom_edition_ring_on_plane(bsp, plane, points, count);
		if (matches == custom_edition_ring_on_plane(bsp, other, points, count) || (i && matches != swap_owners))
			return TRUE;
		swap_owners = matches;
	}
	if (swap_owners)
	{
		for (index = 0; index < bsp->edges.count; index++)
		{
			for (i = 0; i < 2; i++)
			{
				long *owner = &edges[index].surface_indices[i];

				if (*owner == pair[0])
					*owner = pair[1];
				else if (*owner == pair[1])
					*owner = pair[0];
			}
		}
	}
	else
	{
		long first = surfaces[pair[0]].first_edge_index;

		surfaces[pair[0]].first_edge_index = surfaces[pair[1]].first_edge_index;
		surfaces[pair[1]].first_edge_index = first;
	}
	tag_validate_correct(validation, "surfaces %ld and %ld had their %s transposed",
		pair[0], pair[1], swap_owners ? "edge owners" : "first edges");
	return TRUE;
}
