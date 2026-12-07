/* A model part carries its shader and a centroid in the default pose.
   Use the same centroid transform as the visible transparent-model pass.
   Only the material lookup survives a frame. */
static struct model_emission_cache
{
	const struct model *model;
	int emits;
} model_materials[64];

static struct model_light_candidate
{
	long object;
	int component;
	float score;
	struct emitter_sample sample;
} model_lights[EMITTER_LIGHTS];
static int model_light_count;

static int material_emission(const struct model *model, int shader, real_rgb_color *emission)
{
	struct model_shader_reference const *ref;
	if (!VALID_INDEX(shader, model->shaders.count)) return FALSE;
	ref = TAG_BLOCK_GET_ELEMENT(&model->shaders, shader, struct model_shader_reference);
	return ref->shader.index != NONE &&
		shader_emission(&shader_definition_get(ref->shader.index)->base.radiosity, emission);
}

static int model_emits(long index, const struct model *model)
{
	struct model_emission_cache *entry = &model_materials[DATUM_INDEX_TO_ABSOLUTE_INDEX(index) % NUMBEROF(model_materials)];
	if (entry->model != model)
	{
		int shader;
		real_rgb_color emission;
		entry->model = model;
		entry->emits = FALSE;
		for (shader = 0; shader < model->shaders.count; shader++)
			if (material_emission(model, shader, &emission)) { entry->emits = TRUE; break; }
	}
	return entry->emits;
}

static void admit_model_light(long object, int component, const real_point3d *position, const real_rgb_color *emission)
{
	float peak = MAX(emission->red, MAX(emission->green, emission->blue));
	float distance = 25.f, score;
	short player;
	int slot, channel;
	struct emitter_sample sample = {0};
	for (player = local_player_get_next(NONE); player != NONE; player = local_player_get_next(player))
	{
		const struct observer_result *camera = observer_get_camera(player);
		if (camera) distance = MIN(distance, distance3d(position, &camera->position));
	}
	if (!(distance < 25.f)) return;
	score = peak / (1.f + distance * distance);
	for (slot = 0; slot < model_light_count && score <= model_lights[slot].score; slot++) {}
	if (slot >= EMITTER_LIGHTS) return;
	if (model_light_count < EMITTER_LIGHTS) model_light_count++;
	memmove(model_lights + slot + 1, model_lights + slot, (model_light_count-slot-1)*sizeof(model_lights[0]));
	sample.kind = EMITTER_RADIOSITY;
	sample.position = *position;
	sample.radius = PIN(sqrtf(peak), .25f, 8.f);
	/* The runtime light stores RGB in [0,1]. Scale all channels together
	   when the authored power exceeds the display exposure. */
	for (channel = 0; channel < 3; channel++)
		sample.color.n[channel] = emission->n[channel] / MAX(100.f, peak);
	sample.strength = PIN((25.f-distance)/3.f, 0.f, 1.f);
	sample.view_gain = 1.f;
	model_lights[slot].object = object;
	model_lights[slot].component = component;
	model_lights[slot].score = score;
	model_lights[slot].sample = sample;
}

static void collect_model_lights(long index, struct object_datum const *object)
{
	long model_index;
	struct model const *model;
	real_matrix4x3 const *nodes;
	int i, p;
	if (TEST_FLAG(object->object.flags, _object_invisible_bit)) return;
	model_index = object_definition_get(object->definition_index)->object.model.index;
	if (model_index == NONE) return;
	model = model_definition_get(model_index);
	if (!model_emits(model_index, model) || model->nodes.count < 1 ||
		(unsigned long)model->nodes.count > object->object.node_matrices.size / sizeof(*nodes)) return;
	nodes = object_get_node_matrices(index);
	if (!nodes) return;
	for (i = 0; i < MIN(model->regions.count, MAXIMUM_REGIONS_PER_OBJECT); i++)
	{
		struct model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->regions, i, struct model_region);
		int perm = object->object.region_permutations[i], g;
		struct model_region_permutation const *permutation;
		struct model_geometry const *geometry;
		if (TEST_FLAG(object->object.regions_destroyed_flags, i) || !VALID_INDEX(perm, region->permutations.count)) continue;
		permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, perm, struct model_region_permutation);
		g = model_detail_geometry_index(model, permutation, 4, _model_detail_rules_outside);
		if (!VALID_INDEX(g, model->geometries.count)) continue;
		geometry = TAG_BLOCK_GET_ELEMENT(&model->geometries, g, struct model_geometry);
		for (p = 0; p < geometry->parts.count; p++)
		{
			struct model_geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, p, struct model_geometry_part);
			int shader = part->shader_index, node = part->centroid_primary_node_index;
			struct model_node const *definition;
			real_matrix4x3 pose;
			real_point3d point;
			real_rgb_color emission;
			if ((part->flags & FLAG(_model_geometry_part_stripped_bit)) || !part->triangle_buffer.count ||
				!material_emission(model, shader, &emission)) continue;
			if (!VALID_INDEX(node, model->nodes.count)) node = 0;
			definition = TAG_BLOCK_GET_ELEMENT(&model->nodes, node, struct model_node);
			matrix4x3_multiply(&nodes[node], &definition->runtime_default_inverse_matrix, &pose);
			matrix4x3_transform_point(&pose, &part->centroid, &point);
			/* Components zero and one belong to the marker-based emitters. */
			admit_model_light(index, 2 + p * MAXIMUM_REGIONS_PER_OBJECT + i, &point, &emission);
		}
	}
}
