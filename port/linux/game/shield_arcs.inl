/*
SHIELD_ARCS.INL

Depleted shields (shield_look.c). The renderer owns one sheet of additive
sprites. Neither generating it nor choosing a bone uses the game's RNG.
*/

enum
{
	SHIELD_ARC_FRAMES = 30,
	SHIELD_ARC_SIZE = 512,
	SHIELD_ARC_WIDTH = 100,
	SHIELD_ARC_HEIGHT = 84
};

static struct bitmap_group shield_arcs;
static struct bitmap_group_sequence shield_sequence;
static struct bitmap_group_sprite shield_frames[SHIELD_ARC_FRAMES];
static boolean shield_arcs_attempted;

static void shield_arcs_dispose(void)
{
	if (shield_arcs.bitmaps.address)
		bitmap_delete(shield_arcs.bitmaps.address);
	shield_arcs.bitmaps.address = NULL;
	shield_arcs_attempted = FALSE;
}

static uint32_t shield_arc_random(uint32_t value)
{
	value ^= value >> 16;
	value *= 0x7feb352du;
	value ^= value >> 15;
	value *= 0x846ca68bu;
	return value ^ (value >> 16);
}

/* Adjacent frames share the large bends. Small kinks change faster. */
static real shield_arc_noise(unsigned seed, int frame, int interval)
{
	int key = frame / interval;
	real fraction = (real)(frame % interval) / interval;
	real a = (real)(shield_arc_random(seed + key) & 255);
	real b = (real)(shield_arc_random(seed + (key + 1) % (SHIELD_ARC_FRAMES / interval)) & 255);

	return (a + (b - a) * fraction) / 127.5f - 1.f;
}

static void shield_arc_spark(pixel32 *pixels, real x, real y, real brightness)
{
	int i, j;

	for (j = (int)y - 2; j <= (int)y + 3; j++)
	{
		for (i = (int)x - 2; i <= (int)x + 3; i++)
		{
			real dx = x - i, dy = y - j;
			real distance_squared = dx * dx + dy * dy;
			real light;
			pixel32 *pixel;
			unsigned red, green, blue;

			if (distance_squared > 7.f || i < 1 || i >= SHIELD_ARC_WIDTH - 1 ||
				j < 1 || j >= SHIELD_ARC_HEIGHT - 1)
				continue;
			light = brightness * (1.f - distance_squared / 7.f) / (1.f + distance_squared);
			red = (unsigned)MIN(255.f, 340.f * light);
			green = (unsigned)MIN(255.f, light * (110.f + 142.f * light));
			blue = (unsigned)PIN((light - .38f) * 385.f, 0.f, 255.f);
			pixel = pixels + j * SHIELD_ARC_SIZE + i;
			*pixel = MAX(*pixel, (0xff000000u | (red << 16) | (green << 8) | blue));
		}
	}
}

static void shield_arc_frame(pixel32 *pixels, int frame)
{
	int strand, step, i;

	for (strand = 0; strand < 3; strand++)
	{
		unsigned path = 4096 * (strand + 1);
		real slope = 14.f * shield_arc_noise(37, frame, 6);
		real height = 42.f + 6.f * shield_arc_noise(path, frame, 5);
		real span = (strand == 0 ? 14.f : strand == 1 ? -14.f : 0.f) +
			10.f * shield_arc_noise(path + 8, frame, 6);
		real x = 12.f, y = height - slope;
		real strength = strand == 2 ? .48f : 1.f;

		for (step = 1; step <= 32; step++)
		{
			unsigned seed = path + 32 * step;
			real t = step / 32.f;
			real width = 4.f * t * (1.f - t);
			real bend = shield_arc_noise(path + 1024 + step / 4, frame, 5);
			real kink = shield_arc_noise(seed, frame, 3);
			real next_x = 12.f + t * 76.f + width * 3.f * shield_arc_noise(seed + 8, frame, 3);
			real next_y = height + slope * (2.f * t - 1.f) + width * (span + 9.f * bend + 6.f * kink);
			real intensity = strength * (.84f + .46f * shield_arc_noise(seed + 16, frame, 2)) *
				MIN(1.f, width * 3.f);
			real dx = next_x - x, dy = next_y - y;
			int count = 1 + (int)MAX(ABS(dx), ABS(dy));

			for (i = 0; i < count; i++)
				shield_arc_spark(pixels, x + dx * i / count, y + dy * i / count, intensity);
			x = next_x;
			y = next_y;
		}
	}
}

static boolean shield_arcs_prepare(void)
{
	struct bitmap_data *bitmap;
	pixel32 *pixels;
	short frame;

	if (shield_arcs_attempted)
		return shield_arcs.bitmaps.address != NULL;
	shield_arcs_attempted = TRUE;
	bitmap = bitmap_2d_new(SHIELD_ARC_SIZE, SHIELD_ARC_SIZE, 0, 11);
	if (!bitmap || !bitmap->base_address || !rasterizer_bitmap_new(bitmap) || !bitmap->hardware_format)
	{
		bitmap_delete(bitmap);
		return FALSE;
	}
	pixels = bitmap->base_address;
	memset(pixels, 0, SHIELD_ARC_SIZE * SHIELD_ARC_SIZE * sizeof(*pixels));
	for (frame = 0; frame < SHIELD_ARC_FRAMES; frame++)
	{
		struct bitmap_group_sprite *sprite = &shield_frames[frame];
		int x = frame % 5 * SHIELD_ARC_WIDTH;
		int y = frame / 5 * SHIELD_ARC_HEIGHT;

		shield_arc_frame(pixels + y * SHIELD_ARC_SIZE + x, frame);
		sprite->bounds.x0 = (real)x / SHIELD_ARC_SIZE;
		sprite->bounds.x1 = (real)(x + SHIELD_ARC_WIDTH) / SHIELD_ARC_SIZE;
		sprite->bounds.y0 = (real)y / SHIELD_ARC_SIZE;
		sprite->bounds.y1 = (real)(y + SHIELD_ARC_HEIGHT) / SHIELD_ARC_SIZE;
		sprite->registration_point.x = .5f * SHIELD_ARC_WIDTH / SHIELD_ARC_SIZE;
		sprite->registration_point.y = .5f * SHIELD_ARC_HEIGHT / SHIELD_ARC_SIZE;
	}
	rasterizer_bitmap_changed(bitmap);
	shield_sequence.sprites.address = shield_frames;
	shield_sequence.sprites.count = SHIELD_ARC_FRAMES;
	shield_arcs.sequences.address = &shield_sequence;
	shield_arcs.sequences.count = 1;
	shield_arcs.bitmaps.address = bitmap;
	shield_arcs.bitmaps.count = 1;
	return TRUE;
}

static void shield_arcs_draw(long object_index, long model_index, real_matrix4x3 const *nodes,
	short node_count, real const *values, boolean arms, real now)
{
	struct model const *model = model_definition_get(model_index);
	struct build_sprite_data sprites;
	short slot, count = arms ? 2 : 6;

	if (!cache_file_tag_cache_contains(model, sizeof(*model)) || model->nodes.count < 2 || model->nodes.count > node_count ||
		model->nodes.count > MAXIMUM_NODES_PER_MODEL || !shield_arcs_prepare())
		return;
	build_sprites_begin(&sprites, count, NONE, &global_shader_effect_additive,
		arms ? FLAG(_build_sprites_first_person_bit) : 0);
	for (slot = 0; slot < count; slot++)
	{
		real phase = now + slot * .173f;
		uint32_t cycle = (uint32_t)phase;
		uint32_t seed = shield_arc_random((uint32_t)object_index ^ (cycle * 31 + slot * 997));
		real life = .5f + (seed & 255) * (.5f / 255.f);
		real age = phase - (real)cycle;
		real_point3d position;
		real_vector3d direction;
		real fade, radius, offset;
		short node;

		if (age >= life)
			continue;
		node = 1 + ((seed >> 8) % (model->nodes.count - 1));
		position = nodes[node].position;
		vector_from_points3d(&position, &render.camera.position, &direction);
		if (normalize3d(&direction) <= 0.f)
			continue;
		offset = arms ? viewmodel_shield_offset_amount(values, .03f) : .025f;
		point_from_line3d(&position, &direction, offset, &position);
		radius = (arms ? .025f : .05f) * (1.f + ((seed >> 16) & 255) / 255.f);
		/* Near the eye a world-sized bolt can cover most of the weapon.
		Limit its radius to the arms' projected stand-off times sixteen. */
		if (arms)
			radius = MIN(radius, 16.f * offset);
		fade = MIN(1.f, MIN(age / .05f, (life - age) / .15f));
		build_sprite_from_bitmap_group(&shield_arcs, &sprites, _build_sprite_normal, 0,
			(short)(age * SHIELD_ARC_FRAMES), &position, &direction, (seed >> 24) * (.8f / 255.f) - .4f,
			2.f * radius / SHIELD_ARC_WIDTH, global_real_argb_white, fade, 0);
	}
	build_sprites_end(&sprites);
}
