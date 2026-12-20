/*
SHIELD_LOOK.C

Enhanced uses the player's own plasma shader, with a different stand-off
and a short flare as the shield recharges. A custom shield, including one
drawn as a separate material on the hands, keeps its entire presentation.
*/

#include "cseries.h"
#include "cseries/cseries_windows.h"
#include "real_math.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_model_types.h"
#include "rasterizer/xbox/rasterizer_xbox_hardware_bitmaps.h"
#include "render/render.h"
#include "render/render_sprite.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_files.h"
#include "units/units.h"
#include "halo_port_limits.h"
#include "mods.h"
#include "network_host_policy.h"
#include "shield_look.h"
#include "viewmodel_shield.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

char const *config_string(char const *name);
unsigned long config_changes(void);
boolean tag_index_is_group(long tag_index, long group_tag);

/* the plasma fields read by rasterizer_plasma_energy_draw (tag_schema_render.c) */
struct shield_plasma
{
	struct shader shader;
	byte reserved28[4];
	short intensity_exponent_source, pad2E;
	real intensity_exponent;
	short offset_exponent_source, pad36;
	real offset_amount, offset_exponent;
	byte reserved40[0x20];
	real perpendicular_alpha;
	real_rgb_color perpendicular_color;
	real parallel_alpha;
	real_rgb_color parallel_color;
	short color_source;
	byte reserved82[0x3E];
	real primary_period;
	real_vector3d primary_direction;
	real primary_scale;
	struct tag_reference primary_map;
	byte reservedE4[0x24];
	real secondary_period;
	real_vector3d secondary_direction;
	real secondary_scale;
	struct tag_reference secondary_map;
	byte reserved12C[0x20];
};

typedef char shield_plasma_size_assert[sizeof(struct shield_plasma) == 0x14C ? 1 : -1];

struct shield_recharge
{
	long object_index;
	real seen, full;
	boolean charging, retreating;
};

static struct shield_recharge recharges[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static struct
{
	long definition_index, hands_index;
	boolean stock;
} shield_definitions[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static short shield_definition_count;
static unsigned long shield_changes = (unsigned long)-1;
static boolean enhanced;

#include "shield_arcs.inl"

void shield_look_reset(void)
{
	shield_arcs_dispose();
	shield_definition_count = 0;
	memset(recharges, 0, sizeof(recharges));
}

void shield_look_update(void)
{
	static unsigned long scans;
	static boolean requested;
	boolean enabled;

	if (shield_changes != config_changes())
	{
		char const *look = config_string("display.shield_look");

		shield_changes = config_changes();
		requested = look && !strcmp(look, "classic_with_sprinkles");
	}
	enabled = requested && network_shield_look_allowed();
	if (enhanced && (!enabled || scans != port_mods_scans()))
		shield_look_reset();
	if (enabled)
		scans = port_mods_scans();
	enhanced = enabled;
}

/* ---------- the stock player shield */

static boolean shield_stock_plasma(struct shield_plasma const *p)
{
	return p->shader.base.type == 10 && p->intensity_exponent_source == 2 &&
		p->intensity_exponent == 1.f && p->offset_exponent_source == 2 &&
		p->offset_amount == .03f && p->offset_exponent == 2.f &&
		p->perpendicular_alpha == 1.f && p->parallel_alpha == 1.f && p->color_source == 0 &&
		p->perpendicular_color.red == 1.f && p->perpendicular_color.green == .545098f &&
		p->perpendicular_color.blue == .243137f && p->parallel_color.red == .0666667f &&
		p->parallel_color.green == .0666667f && p->parallel_color.blue == 1.f &&
		p->primary_period == 2.2f && p->primary_scale == 10.f &&
		p->primary_direction.i == 2.f && p->primary_direction.j == 0.f && p->primary_direction.k == -.3f &&
		p->secondary_period == 3.f && p->secondary_scale == 6.f &&
		p->secondary_direction.i == 0.f && p->secondary_direction.j == 2.f && p->secondary_direction.k == .5f &&
		p->primary_map.index != NONE && p->primary_map.index == p->secondary_map.index;
}

/* A replacement noise volume can keep all the original shader fields.
Check only the volume the modifier uses, once per definition. */
static boolean shield_stock_noise(long index)
{
	struct bitmap_group *group;
	struct bitmap_data *bitmap;
	boolean complete = FALSE;
	uint32_t hash = 2166136261u;
	byte *pixels;
	long size, i;

	if (!tag_index_is_group(index, BITMAP_GROUP_TAG))
		return FALSE;
	group = bitmap_group_get(index);
	if (!cache_file_tag_cache_contains(group, sizeof(*group)) || group->bitmaps.count != 1 ||
		!cache_file_tag_cache_contains(group->bitmaps.address, sizeof(*bitmap)))
		return FALSE;
	bitmap = group->bitmaps.address;
	if (mod_bitmaps_contain(bitmap) || bitmap->width != 32 || bitmap->height != 32 || bitmap->depth != 32 ||
		bitmap->type != 1 || bitmap->mipmap_count != 5 || (bitmap->format != 3 && bitmap->format != 11) ||
		(bitmap->flags & 0x16) || bitmap->pixels_offset < 0)
		return FALSE;
	/* (six levels of A8Y8 or ARGB, with room for the last sector of an Xbox read) */
	size = bitmap->format == 3 ? 74898 : 149796;
	if (bitmap->pixels_size < size)
		return FALSE;
	pixels = calloc(1, (size + 511) & ~511);
	if (!pixels)
		return FALSE;
	cache_file_read(index, bitmap->pixels_offset, size, pixels, &complete, TRUE);
	while (!complete)
		SwitchToThread();
	for (i = 0; i < size; i++)
		hash = (hash ^ pixels[i]) * 16777619u;
	free(pixels);
	return complete == TRUE && (bitmap->format == 3 ?
		(bitmap->flags & 8) && hash == 0xf2f70788u :
		(bitmap->flags & 8) ? hash == 0x18ac1e94u : hash == 0xe7f72da4u);
}

static boolean shield_stock_model(long model_index, boolean hands)
{
	struct model *model;
	struct model_material
	{
		struct tag_reference shader;
		short permutation, pad;
		long unused[3];
	} const *materials;
	long i;

	if (!tag_index_is_group(model_index, MODELS_GROUP_TAG))
		return FALSE;
	model = model_definition_get(model_index);
	if (!cache_file_tag_cache_contains(model, sizeof(*model)) || model->shaders.count <= 0 ||
		model->shaders.count > MAXIMUM_SHADERS_PER_MODEL ||
		!cache_file_tag_cache_contains(model->shaders.address, model->shaders.count * sizeof(*materials)))
		return FALSE;
	materials = model->shaders.address;
	for (i = 0; i < model->shaders.count; i++)
	{
		long index = materials[i].shader.index;
		struct shader *shader;
		word flags;

		if (!tag_index_is_group(index, SHADER_DEFINITION_TAG))
			return FALSE;
		shader = shader_definition_get(index);
		if (!cache_file_tag_cache_contains(shader, sizeof(*shader) + sizeof(flags)))
			return FALSE;
		/* The body has additive generator lights. Hands have no overlays. */
		if (!hands && tag_get_group_tag(index) == 'schi')
		{
			struct generator_light
			{
				struct shader shader;
				byte counter, flags;
				short map_type, blend, fade, source, pad;
				real spacing;
				struct tag_reference lens;
				struct tag_block layers, maps;
			} const *light = (struct generator_light const *)shader;

			if (cache_file_tag_cache_contains(light, sizeof(*light)) && light->flags == 2 &&
				light->map_type == 0 && light->blend == 3 && light->fade == 0 &&
				light->lens.index == NONE && !light->layers.count && light->maps.count == 1)
				continue;
			return FALSE;
		}
		/* (an alpha-blended model decal can itself be a shell) */
		memcpy(&flags, shader + 1, sizeof(flags));
		if (tag_get_group_tag(index) != 'soso' || TEST_FLAG(flags, 3))
			return FALSE;
	}
	return TRUE;
}

static boolean shield_stock_definition(long index, long hands_index, struct shield_plasma const *plasma)
{
	struct _object_definition const *definition = &object_definition_get(index)->object;
	struct object_function_definition const *hit;
	struct object_attachment_definition const *attachment;
	long i;

	if (!cache_file_tag_cache_contains(definition, sizeof(*definition)) ||
		!tag_index_is_group(definition->modifier_shader.index, 'spla') ||
		!cache_file_tag_cache_contains(plasma, sizeof(*plasma)) || !shield_stock_plasma(plasma) ||
		definition->model.index == NONE || definition->widgets.count ||
		definition->function_modes[0] != _object_function_recent_shield_damage ||
		definition->function_modes[1] != _object_function_shield_vitality ||
		definition->function_modes[2] || definition->function_modes[3] ||
		definition->functions.count != 2 ||
		!cache_file_tag_cache_contains(definition->functions.address, 2 * sizeof(*hit)))
		return FALSE;
	hit = (struct object_function_definition const *)definition->functions.address + 1;
	if (hit->flags || hit->function_type || hit->period != 1.f || hit->scale_function_by_function_index != 1 ||
		hit->map_result_to_transition_function != 2 || hit->wobble_magnitude || hit->step_count ||
		hit->sawtooth_count || hit->add_function_index || hit->scale_result_by_function_index ||
		hit->bounds_mode || hit->lower_bound != 0.f || hit->upper_bound != 1.f ||
		hit->turn_off_with_function_index != NONE || hit->scale_by)
		return FALSE;
	if (definition->attachments.count < 0 || definition->attachments.count > MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT ||
		(definition->attachments.count && !cache_file_tag_cache_contains(definition->attachments.address,
			definition->attachments.count * sizeof(*attachment))))
		return FALSE;
	attachment = definition->attachments.address;
	for (i = 0; i < definition->attachments.count; i++)
		if (attachment[i].type.group_tag != 'ligh')
			return FALSE;
	return shield_stock_model(definition->model.index, FALSE) && shield_stock_model(hands_index, TRUE) &&
		shield_stock_noise(plasma->primary_map.index);
}

static boolean shield_stock(long definition_index, struct shield_plasma const *plasma, long *hands_index)
{
	struct game_globals *globals = scenario_get_game_globals();
	struct game_globals_first_person_interface *first_person;
	short i;

	if (!cache_file_tag_cache_contains(globals, sizeof(*globals)) || globals->first_person_interface.count != 1 ||
		!cache_file_tag_cache_contains(globals->first_person_interface.address, sizeof(*first_person)))
		return FALSE;
	first_person = globals->first_person_interface.address;
	*hands_index = first_person->hands.index;
	if (*hands_index == NONE)
		return FALSE;
	for (i = 0; i < shield_definition_count; i++)
		if (shield_definitions[i].definition_index == definition_index &&
			shield_definitions[i].hands_index == *hands_index)
			return shield_definitions[i].stock;
	if (i == NUMBEROF(shield_definitions))
		return FALSE;
	shield_definition_count++;
	shield_definitions[i].definition_index = definition_index;
	shield_definitions[i].hands_index = *hands_index;
	shield_definitions[i].stock = shield_stock_definition(definition_index, *hands_index, plasma);
	return shield_definitions[i].stock;
}

/* ---------- presentation */

static real shield_ease(real value)
{
	value = PIN(value, 0.f, 1.f);
	return value * value * (3.f - 2.f * value);
}

static real shield_recharge_fade(struct shield_recharge *state, long object_index, real now,
	real vitality, boolean charging)
{
	if (state->object_index != object_index || now < state->seen || now - state->seen > 1.f)
	{
		state->object_index = object_index;
		state->charging = state->retreating = FALSE;
	}
	state->seen = now;
	if (vitality > 0.f && vitality < 1.f && charging)
	{
		state->charging = TRUE;
		state->retreating = FALSE;
		return shield_ease(vitality / .06f);
	}
	if (vitality == 1.f)
	{
		if (state->charging)
		{
			state->charging = FALSE;
			state->retreating = TRUE;
			state->full = now;
		}
		if (state->retreating && now - state->full < .5f)
			return 1.f - shield_ease((now - state->full) * 2.f);
	}
	state->charging = state->retreating = FALSE;
	return 0.f;
}

void shield_look_apply(long object_index, long model_index, real_matrix4x3 const *nodes,
	struct render_model_effect *effect, boolean arms)
{
	struct unit_datum *unit;
	struct shield_plasma *plasma;
	struct shield_recharge *state;
	long player, hands_index;
	real now, vitality, fade, hit;

	if (!enhanced || !effect->modifier_shader || !effect->modifier_animation.values || !nodes)
		return;
	unit = (struct unit_datum *)object_try_and_get(object_index);
	if (!unit || unit->object.type != _object_type_biped || unit->unit.player_index == NONE)
		return;
	player = DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index);
	plasma = (struct shield_plasma *)effect->modifier_shader;
	if (player < 0 || player >= NUMBEROF(recharges) ||
		!shield_stock(unit->definition_index, plasma, &hands_index) || (arms && hands_index != model_index))
		return;
	state = &recharges[player];
	now = global_frame_parameters.game_time_sec;
	vitality = unit->object.shield_vitality;
	if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit) || unit->unit.active_camouflage > 0.f ||
		TEST_FLAG(unit->object.damage_flags, _object_shield_over_charging_bit) || vitality > 1.f ||
		!(now >= 0.f && now < 10000000.f))
	{
		state->charging = state->retreating = FALSE;
		return;
	}
	fade = shield_recharge_fade(state, object_index, now, vitality,
		TEST_FLAG(unit->object.damage_flags, _object_shield_charging_bit));
	if (vitality <= 0.f && TEST_FLAG(unit->object.damage_flags, _object_shield_depleted_bit))
		shield_arcs_draw(object_index, model_index, nodes, arms ? MAXIMUM_NODES_PER_MODEL :
			unit->object.node_matrices.size / (short)sizeof(*nodes), effect->modifier_animation.values, arms, now);

	hit = effect->modifier_animation.values[1];
	if (!fade && (arms || !(hit > 0.f)))
		return;
	/* (the queued draw keeps the map's textures and the original animation
	values, including the arms' identity for the field-of-view limit) */
	plasma = rasterizer_memory_alloc(plasma, sizeof(*plasma));
	if (!plasma)
		return;
	effect->modifier_shader = &plasma->shader;
	if (fade > 0.f)
	{
		real progress = shield_ease(vitality);
		real intensity = (.22f + .25f * progress) * fade * (1.f + .75f * (1.f - fade));

		/* A recharge can still be visible when the hit function is zero.
		Use constant alpha and displacement until the layer retreats. */
		plasma->intensity_exponent_source = 0;
		plasma->perpendicular_alpha = plasma->parallel_alpha = MAX(hit, intensity);
		plasma->offset_exponent = 0.f;
		plasma->offset_amount = (arms ? .03f : .0125f * 1.15f) * (.3f + .7f * progress) * fade;
	}
	else
	{
		plasma->offset_amount = .0125f;
		plasma->offset_exponent = .5f;
	}
}
