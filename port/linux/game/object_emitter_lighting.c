/* Render-time lights sampled from objects, including shields, weapons,
   vehicles, powerups and flame streams. */
#include "cseries.h"
#include "objects/objects.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "tag_files/tag_files.h"
#include "models/model_definitions.h"
#include "cache/cache_files.h"
#include "model_geometry_types.h"
#include "model_detail.h"
#include "shader_emission.h"
#include "modern_shadows.h"
#include "game/game_engine.h"
#include "items/weapons.h"
#include "units/units.h"
#include "camera/observer.h"
#include "game/players.h"
#include "object_emitter_lighting.h"
#include "plasma_lighting.h"
#include "held_weapon_lighting.h"
#include "authored_emitter_lighting.h"
#include "plasma_occlusion.h"
#include <math.h>
#include <string.h>

#include "lighting_config.h"
void render_interpolation_object_point(long object, real_point3d *point);
real render_interpolation_game_time_sec(long ticks);
long light_port_glow_definition_get(void);
boolean light_port_glow_set(long light, long owner, real_rgb_color const *color, real radius);
boolean light_port_glow_move(long light, real_point3d const *position);

struct emitter_sample
{
	int kind, owner_unshadowed;
	real strength, radius, view_gain;
	real_rgb_color color;
	real_point3d position;
	real_vector3d direction;
};
enum { EMITTER_FUEL_ROD = 1, EMITTER_AMMO_COUNTER = 3, EMITTER_NEEDLER, EMITTER_VEHICLE, EMITTER_WORLD, EMITTER_FLAME, EMITTER_RADIOSITY };

static const struct ambient_profile
{
	long group;
	const char *name;
	int kind;
	real radius;
	real_rgb_color color;
	const char *marker;
	int function, second_marker;
	real idle;
	real forward_offset;
	int owner_unshadowed;
} ambient_profiles[] = {
	{'vehi', "vehicles\\c_dropship\\c_dropship", EMITTER_VEHICLE, 3.5f, {0.25f, 0.45f, 1.0f}, "hover thrusters", 2, 4, 0.35f},
	{'eqip', "powerups\\over shield", EMITTER_WORLD, 1.6f, {1.0f, 0.18f, 0.08f}, NULL, 0, 0, 0.0f},
	{'eqip', "powerups\\active camouflage", EMITTER_WORLD, 1.6f, {0.15f, 0.35f, 1.0f}, NULL, 0, 0, 0.0f},
	{'scen', "scenery\\teleporter_shield\\teleporter", EMITTER_WORLD, 2.4f, {0.2f, 1.0f, 0.35f}, NULL, 0, 0, 0.0f},
	{'vehi', "vehicles\\ghost\\ghost_mp", EMITTER_VEHICLE, 1.8f, {0.15f, 0.35f, 1.0f}, "running lights", 0, 1, 0.0f, 0.02f, TRUE},
};
static long ambient_identities[NUMBEROF(ambient_profiles)], flame_definition;
static int ambient_ready;

/* One centroid per live firing owner, not a light per flame projectile.
   This bounds both allocation and occlusion work independently of fire rate. */
enum { FLAME_STREAMS = 8 };
static struct flame_stream
{
	long owner;
	int count;
	real_point3d sum;
} flames[FLAME_STREAMS];
static int flame_count;

static int ambient_emitter_lighting_enabled(void)
{
	return lighting_config_boolean("display.vehicle_lighting") || lighting_config_boolean("display.world_lighting") ||
		(lighting_config_boolean("display.plasma_lighting") && (!ambient_ready || flame_definition != NONE));
}

static void ambient_emitter_lighting_forget(void)
{
	ambient_ready = FALSE;
	flame_count = 0;
}

static unsigned long ambient_emitter_lighting_begin(void)
{
	struct object_iterator iterator;
	struct object_datum *object;
	unsigned long mask = 0;
	int i;
	flame_count = 0;
	if (!ambient_emitter_lighting_enabled())
		return 0;
	if (!ambient_ready)
	{
		for (i = 0; i < NUMBEROF(ambient_profiles); i++)
			ambient_identities[i] = tag_loaded(ambient_profiles[i].group, ambient_profiles[i].name);
		flame_definition = tag_loaded('proj', "weapons\\flamethrower\\flame");
		ambient_ready = TRUE;
	}
	if (lighting_config_boolean("display.vehicle_lighting")) mask |= _object_mask_vehicle;
	if (lighting_config_boolean("display.world_lighting")) mask |= _object_mask_equipment | _object_mask_scenery;
	if (!lighting_config_boolean("display.plasma_lighting") || flame_definition == NONE)
		return mask;
	object_iterator_new(&iterator, _object_mask_projectile, 0);
	while ((object = object_iterator_next(&iterator)) != NULL)
	{
		real_point3d point;
		/* Model-less flame projectiles are marked invisible by the object
		   renderer; their stock particle stream is nevertheless visible. */
		if (object->definition_index != flame_definition ||
			(TEST_FLAG(object->object.flags, _object_invisible_bit) &&
			 object_definition_get(object->definition_index)->object.model.index != NONE) ||
			object->object.owner_object_index == NONE || !object_try_and_get(object->object.owner_object_index))
			continue;
		for (i = 0; i < flame_count; i++)
			if (flames[i].owner == object->object.owner_object_index)
				break;
		if (i == flame_count)
		{
			if (flame_count == FLAME_STREAMS)
				continue;
			memset(&flames[i], 0, sizeof(flames[i]));
			flames[i].owner = object->object.owner_object_index;
			flame_count++;
		}
		point = object->object.position;
		render_interpolation_object_point(iterator.index, &point);
		flames[i].sum.x += point.x;
		flames[i].sum.y += point.y;
		flames[i].sum.z += point.z;
		flames[i].count++;
	}
	if (flame_count) mask |= _object_mask_biped | _object_mask_vehicle | _object_mask_weapon;
	return mask;
}

static int ambient_emitter_lighting_sample(long index, int component, struct emitter_sample *sample)
{
	struct object_datum *object = object_try_and_get(index);
	struct object_marker markers[8];
	int i, marker;
	if (!object || TEST_FLAG(object->object.flags, _object_invisible_bit))
		return FALSE;
	if (!component && lighting_config_boolean("display.plasma_lighting"))
		for (i = 0; i < flame_count; i++)
			if (flames[i].owner == index)
			{
				sample->kind = EMITTER_FLAME;
				sample->owner_unshadowed = FALSE;
				sample->position.x = flames[i].sum.x / flames[i].count;
				sample->position.y = flames[i].sum.y / flames[i].count;
				sample->position.z = flames[i].sum.z / flames[i].count;
				sample->color.red = 1.0f;
				sample->color.green = 0.38f;
				sample->color.blue = 0.06f;
				sample->radius = 2.8f;
				sample->strength = MIN(1.0f, flames[i].count * 0.2f);
				return TRUE;
			}
	if (!ambient_ready || object->object.parent_object_index != NONE ||
		object->object.node_matrices.size < sizeof(real_matrix4x3))
		return FALSE;
	for (i = 0; i < NUMBEROF(ambient_profiles); i++)
	{
		const struct ambient_profile *profile = &ambient_profiles[i];
		if (ambient_identities[i] == NONE || object->definition_index != ambient_identities[i] ||
			!lighting_config_boolean(profile->kind == EMITTER_VEHICLE ? "display.vehicle_lighting" : "display.world_lighting"))
			continue;
		sample->kind = profile->kind;
		sample->owner_unshadowed = profile->owner_unshadowed;
		sample->radius = profile->radius;
		sample->color = profile->color;
		sample->strength = 0.8f;
		if (profile->kind == EMITTER_VEHICLE)
		{
			/* Two separated thruster sources, attached to the authored model.
			   The output follows the authored light/engine function. */
			marker = component ? profile->second_marker : 0;
			if (object_get_marker_by_name(index, profile->marker, markers, NUMBEROF(markers)) <= marker)
				return FALSE;
			sample->position = markers[marker].matrix.position;
			/* Sample just outside the emitting surface. The marker's local
			   normal follows either side of the animated/scaled vehicle. */
			if (profile->forward_offset)
			{
				real offset = profile->forward_offset * markers[marker].matrix.scale;
				sample->position.x += offset * markers[marker].matrix.forward.i;
				sample->position.y += offset * markers[marker].matrix.forward.j;
				sample->position.z += offset * markers[marker].matrix.forward.k;
			}
			/* Dropship thruster surfaces stay luminous at idle; C-out
			   adds throttle intensity. Destroyed vehicles remain dark. */
			sample->strength *= profile->idle + (1.0f - profile->idle) *
				PIN(object->object.outgoing_function_values[profile->function], 0.0f, 1.0f);
			if (object->object.maximum_body_vitality > 0.0f && object->object.body_vitality <= 0.0f)
				sample->strength = 0.0f;
		}
		else
		{
			if (component)
				return FALSE;
			object_get_origin(index, &sample->position);
			render_interpolation_object_point(index, &sample->position);
			/* The luminous portal surface is separate from its unlit base.
			   Do not infer portals from netgame flags or illuminate every pad. */
			if (profile->group == 'scen')
				sample->position.z += 0.35f;
		}
		return TRUE;
	}
	return FALSE;
}

enum { EMITTER_LIGHTS = 8 };
static struct emitter_light
{
	int active, connected, seen, kind, component, owner_unshadowed;
	long object, light, rasterizer;
	real strength, last_time, radius;
	real_point3d position;
	real_vector3d direction;
} emitters[EMITTER_LIGHTS];
static const real_rgb_color emitter_black = {0};

static int model_emission_enabled(void)
{
	return lighting_config_boolean("display.emissive_shader_shadows") &&
		modern_shadows_enabled() && lighting_fixture_shadows_enabled() &&
		game_engine_allow_dynamic_lighting();
}

int object_emitter_lighting_enabled(void)
{
	return lighting_config_boolean("display.jackal_shield_lighting") || lighting_config_boolean("display.fuel_rod_lighting") ||
		lighting_config_boolean("display.covenant_shield_lighting") || lighting_config_boolean("display.ammo_counter_lighting") ||
		lighting_config_boolean("display.needler_lighting") || ambient_emitter_lighting_enabled() || model_emission_enabled();
}

static int emitter_kind_enabled(int kind)
{
	if (kind == EMITTER_RADIOSITY) return model_emission_enabled();
	return lighting_config_boolean(kind == EMITTER_VEHICLE ? "display.vehicle_lighting" :
		kind == EMITTER_WORLD ? "display.world_lighting" : kind == EMITTER_FLAME ? "display.plasma_lighting" : kind == EMITTER_NEEDLER ? "display.needler_lighting" : kind == EMITTER_AMMO_COUNTER ? "display.ammo_counter_lighting" : kind == 2 ? "display.covenant_shield_lighting" :
		kind == EMITTER_FUEL_ROD ? "display.fuel_rod_lighting" : "display.jackal_shield_lighting");
}

/* The off permutation can still carry the arm and the light marker. Look
   for the shield surface in the permutation's most detailed geometry. */
static int biped_shield_surface(struct object_datum *object)
{
	long index = object_definition_get(object->definition_index)->object.model.index;
	struct model *model;
	int i, p;
	if (index == NONE) return FALSE;
	model = model_definition_get(index);
	for (i = 0; i < MIN(model->regions.count, MAXIMUM_REGIONS_PER_OBJECT); i++)
	{
		struct model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, i, struct model_region);
		int selected = object->object.region_permutations[i];
		struct model_region_permutation *permutation;
		if (strcmp(region->name, "shield") || TEST_FLAG(object->object.regions_destroyed_flags, i) ||
			!VALID_INDEX(selected, region->permutations.count)) continue;
		permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, selected, struct model_region_permutation);
		{
			int g = model_detail_geometry_index(model, permutation, 4, _model_detail_rules_outside);
			struct model_geometry *geometry;
			if (!VALID_INDEX(g, model->geometries.count)) continue;
			geometry = TAG_BLOCK_GET_ELEMENT(&model->geometries, g, struct model_geometry);
			for (p = 0; p < geometry->parts.count; p++)
			{
				struct model_geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, p, struct model_geometry_part);
				struct model_shader_reference *ref;
				if ((part->flags & FLAG(_model_geometry_part_stripped_bit)) || !part->triangle_buffer.count ||
					!VALID_INDEX(part->shader_index, model->shaders.count)) continue;
				ref = TAG_BLOCK_GET_ELEMENT(&model->shaders, part->shader_index, struct model_shader_reference);
				if (ref->shader.index != NONE)
				{
					unsigned long group = tag_get_group_tag(ref->shader.index);
					if (group == 'sotr' || group == 'schi') return TRUE;
				}
			}
		}
	}
	return FALSE;
}

static int emitter_shield_visible(struct object_datum *object)
{
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct model *model;
	int i;
	if (definition->object.model.index == NONE ||
		(object->object.maximum_body_vitality > 0.0f && object->object.body_vitality <= 0.0f) ||
		object->object.shield_vitality <= 0.0f ||
		TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
		return FALSE;
	if (object->object.type == _object_type_biped)
		return TRUE;
	model = model_definition_get(definition->object.model.index);
	for (i = 0; i < model->regions.count && i < MAXIMUM_REGIONS_PER_OBJECT; i++)
	{
		struct model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, i, struct model_region);
		if (!strcmp(region->name, "shield"))
			/* Stock base00 is permutation zero; ~shield_off is one. The
			   shield-light marker itself also exists in the off permutation. */
			return object->object.region_permutations[i] == 0 &&
				!TEST_FLAG(object->object.regions_destroyed_flags, i);
	}
	return FALSE;
}

static int emitter_sample(long index, int component, struct emitter_sample *sample)
{
	struct object_datum *object = object_try_and_get(index);
	struct object_marker marker;
	const char *name;
	const char *marker_name;
	real nearest = 25.0f;
	short player;
	int counter_pose;
	sample->view_gain = 1.0f;
	sample->owner_unshadowed = FALSE;
	if (!object || TEST_FLAG(object->object.flags, _object_invisible_bit) ||
		object->object.node_matrices.size < sizeof(real_matrix4x3))
		return FALSE;
	name = tag_get_name(object->definition_index);
	if (!name)
		return FALSE;
	if (ambient_emitter_lighting_sample(index, component, sample))
		marker_name = NULL;
	else if (component)
		return FALSE;
	else if ((object->object.type == _object_type_biped && lighting_config_boolean("display.jackal_shield_lighting") &&
		biped_shield_surface(object)) ||
		(object->object.type == _object_type_scenery && !strcmp(name, "scenery\\c_field_generator\\c_field_generator")))
	{
		sample->kind = object->object.type == _object_type_scenery ? 2 : 0;
		sample->radius = sample->kind == 2 ? 2.8f : 3.6f;
		sample->owner_unshadowed = sample->kind == 0;
		marker_name = "shield light";
		/* The stock shield shader's colour source is change colour C. */
		sample->color = object->object.outgoing_change_colors[2];
		if (sample->kind == 0 && sample->color.blue > sample->color.red * 2.0f)
		{
			/* Blue needs more luminance and reach to illuminate nearby walls. */
			sample->color.red = MAX(sample->color.red, 0.30f);
			sample->color.green = MAX(sample->color.green, 0.42f);
		}
		if (sample->kind == 0 && sample->color.red > sample->color.blue * 2.0f)
		{
			/* Gold shares the blue shield's reach, with brighter warm spill. */
			sample->color.green = MAX(sample->color.green, 0.78f);
			sample->color.blue = MAX(sample->color.blue, 0.24f);
		}
		{
			/* Both stock shield combiners blend change colour C towards red
			   using A-out (stage 3). Use that evaluated animation value, not
			   vitality or our own hit timer, so damage/recovery stay in sync. */
			real flash = PIN(object->object.outgoing_function_values[0], 0.0f, 1.0f);
			sample->color.red += (1.0f - sample->color.red) * flash;
			sample->color.green *= 1.0f - flash;
			sample->color.blue *= 1.0f - flash;
		}
		sample->strength = emitter_shield_visible(object) ?
			0.7f + 0.15f * PIN(object->object.shield_vitality, 0.0f, 1.0f) +
			0.15f * PIN(object->object.recent_shield_damage, 0.0f, 1.0f) : 0.0f;
	}
	else if ((object->object.type == _object_type_weapon && !strcmp(name, "weapons\\fuel rod gun\\fuel rod")) ||
		(object->object.type == _object_type_biped && !strcmp(name, "characters\\hunter\\hunter")))
	{
		/* The rod marker is on the back of this model, not at its muzzle.
		   Dropped rods remain luminous while their stock model still exists. */
		if (object->object.type == _object_type_weapon && object->object.parent_object_index != NONE)
		{
			struct unit_datum *unit = unit_try_and_get(object->object.parent_object_index);
			if (!unit || TEST_FLAG(unit->object.flags, _object_invisible_bit) ||
				unit->unit.current_weapon_index < 0 || unit->unit.current_weapon_index >= MAXIMUM_WEAPONS_PER_UNIT ||
				unit_inventory_get_weapon(object->object.parent_object_index, unit->unit.current_weapon_index) != index)
				return FALSE;
		}
		sample->kind = EMITTER_FUEL_ROD;
		sample->owner_unshadowed = TRUE;
		sample->radius = 1.6f;
		/* The Hunter's visible rods and rodflare marker belong to its animated
		   forearm, not its separate model-less weapon. */
		marker_name = object->object.type == _object_type_biped ? "rodflare" : "lens flare";
		sample->color.red = 0.15f;
		sample->color.green = 1.0f;
		sample->color.blue = 0.05f;
		sample->strength = 0.75f;
	}
	else if (object->object.type == _object_type_weapon &&
		(counter_pose = ammo_counter_lighting_position(index, &sample->position, &sample->direction)))
	{
		sample->kind = EMITTER_AMMO_COUNTER;
		sample->radius = 0.95f;
		sample->color.red = 0.24f;
		sample->color.green = 0.65f;
		sample->color.blue = 1.0f;
		/* Keep view-specific brightness out of the shared temporal history. */
		sample->strength = 0.65f;
		sample->view_gain = counter_pose == 2 ? 1.35f / 0.65f : 1.0f;
		marker_name = NULL;
	}
	else if (object->object.type == _object_type_weapon && needler_lighting_position(index, &sample->position, &sample->direction))
	{
		sample->kind = EMITTER_NEEDLER;
		sample->radius = 1.5f;
		sample->color.red = 1.0f;
		sample->color.green = 0.24f;
		sample->color.blue = 0.85f;
		sample->strength = 0.9f;
		marker_name = NULL;
	}
	else
		return FALSE;
	if (!emitter_kind_enabled(sample->kind))
		return FALSE;
	if (marker_name)
	{
		if (!object_get_marker_by_name(index, marker_name, &marker, 1))
			return FALSE;
		sample->position = marker.matrix.position;
		if (sample->kind == 0)
		{
			/* Clear the forearm/hub around the point-source approximation.
			   This retains radial emission; it does not
			   approximate visibility across the shield's emitting area. */
			real up = 0.06f * marker.matrix.scale;
			real forward = 0.08f * marker.matrix.scale;
			sample->position.x += up * marker.matrix.up.i + forward * marker.matrix.forward.i;
			sample->position.y += up * marker.matrix.up.j + forward * marker.matrix.forward.j;
			sample->position.z += up * marker.matrix.up.k + forward * marker.matrix.forward.k;
		}
	}
	for (player = local_player_get_next(NONE); player != NONE; player = local_player_get_next(player))
	{
		const struct observer_result *camera = observer_get_camera(player);
		if (camera)
			nearest = MIN(nearest, distance3d(&sample->position, &camera->position));
	}
	/* Fade before the admission boundary instead of popping at 25 units. */
	sample->strength *= PIN((25.0f - nearest) / 3.0f, 0.0f, 1.0f);
	return TRUE;
}

static void emitter_release(struct emitter_light *emitter)
{
	if (emitter->active && emitter->light != NONE &&
		light_port_glow_set(emitter->light, NONE, &emitter_black, 0.0f))
		light_delete(emitter->light);
	memset(emitter, 0, sizeof(*emitter));
}

static void emitter_submit(long object_index, int component, struct emitter_sample sample, real now)
{
	int i, slot;
	struct emitter_light *emitter;
	real_rgb_color color;
	real blend;
	long definition;
	slot = NONE;
	for (i = 0; i < EMITTER_LIGHTS; i++)
	{
		if (emitters[i].active && emitters[i].object == object_index && emitters[i].component == component)
		{
			slot = i;
			if (emitters[i].kind != sample.kind) emitter_release(&emitters[i]);
			break;
		}
		if (!emitters[i].active && slot == NONE)
			slot = i;
	}
	if (slot == NONE && sample.kind != EMITTER_RADIOSITY && sample.strength > 0.f)
	{
		for (i = 0; i < EMITTER_LIGHTS; i++)
			if (emitters[i].kind == EMITTER_RADIOSITY) { slot = i; break; }
		if (slot != NONE) emitter_release(&emitters[slot]);
	}
	/* New ambient sources must not displace the baseline's held-weapon
	   and shield lights. Reclaim the weakest ambient slot only when a
	   visible baseline emitter needs one; the eight-light budget stays. */
	if (slot == NONE && sample.kind < EMITTER_VEHICLE && sample.strength > 0.0f)
	{
		for (i = 0; i < EMITTER_LIGHTS; i++)
			if (emitters[i].kind >= EMITTER_VEHICLE &&
				(slot == NONE || emitters[i].strength < emitters[slot].strength))
				slot = i;
		if (slot != NONE) emitter_release(&emitters[slot]);
	}
	if (slot == NONE || (!emitters[slot].active && sample.strength <= 0.0f))
		return;
	emitter = &emitters[slot];
	if (!emitter->active)
	{
		emitter->active = TRUE;
		emitter->object = object_index;
		emitter->kind = sample.kind;
		emitter->position = sample.position;
		emitter->component = component;
		emitter->light = emitter->rasterizer = NONE;
		emitter->last_time = now;
	}
	emitter->seen = TRUE;
	/* Exponential easing has the same response at 30, 60 and 120 FPS.
	   Repeated views at the same render time do not advance the fade. */
	blend = 1.0f - (real)exp(-(double)PIN(now - emitter->last_time, 0.0f, 0.25f) / 0.08);
	emitter->strength += (sample.strength - emitter->strength) * blend;
	emitter->last_time = now;
	if (sample.kind == EMITTER_FLAME)
	{
		/* Particle-only objects have no model pose to interpolate. Smooth
		   their bounded centroid with the same render-time response. */
		emitter->position.x += (sample.position.x - emitter->position.x) * blend;
		emitter->position.y += (sample.position.y - emitter->position.y) * blend;
		emitter->position.z += (sample.position.z - emitter->position.z) * blend;
		sample.position = emitter->position;
	}
	emitter->radius = sample.radius;
	emitter->owner_unshadowed = sample.owner_unshadowed;
	if (sample.kind == EMITTER_AMMO_COUNTER || sample.kind == EMITTER_NEEDLER)
	{
		emitter->position = sample.position;
		emitter->direction = sample.direction;
	}
	if (emitter->strength < 0.002f)
	{
		if (sample.strength <= 0.0f)
			emitter_release(emitter);
		return;
	}
	color.red = sample.color.red * emitter->strength * sample.view_gain;
	color.green = sample.color.green * emitter->strength * sample.view_gain;
	color.blue = sample.color.blue * emitter->strength * sample.view_gain;
	if (emitter->light == NONE)
	{
		definition = light_port_glow_definition_get();
		if (definition != NONE)
			emitter->light = light_new_unattached(definition, NONE, 0, &sample.position, global_forward3d, 0.0f);
	}
	if (!light_port_glow_set(emitter->light, NONE, &color, emitter->radius) ||
		!light_port_glow_move(emitter->light, &sample.position))
	{
		emitter_release(emitter);
		return;
	}
	emitter->connected = TRUE;
}

#include "model_emission.inl"

void object_emitter_lighting_update(void)
{
	struct object_iterator iterator;
	struct object_datum *object;
	unsigned long mask;
	int i, component;
	int model_emission = model_emission_enabled();
	real now = render_interpolation_game_time_sec(game_time_get());
	for (i = 0; i < EMITTER_LIGHTS; i++)
	{
		if (emitters[i].active && (!emitter_kind_enabled(emitters[i].kind) || now < emitters[i].last_time))
			emitter_release(&emitters[i]);
		emitters[i].seen = FALSE;
	}
	if (!object_emitter_lighting_enabled())
		return;
	mask = ambient_emitter_lighting_begin();
	model_light_count = 0;
	if (lighting_config_boolean("display.jackal_shield_lighting") || lighting_config_boolean("display.fuel_rod_lighting"))
		mask |= _object_mask_biped;
	if (lighting_config_boolean("display.fuel_rod_lighting") || lighting_config_boolean("display.ammo_counter_lighting") ||
		lighting_config_boolean("display.needler_lighting"))
		mask |= _object_mask_weapon;
	if (lighting_config_boolean("display.covenant_shield_lighting")) mask |= _object_mask_scenery;
	/* With no live stream and no enabled object emitters, skip the object
	   walk. Still release unseen stream lights below. */
	object_iterator_new(&iterator, model_emission ? _object_mask_all : mask, 0);
	while ((mask || model_emission) && (object = object_iterator_next(&iterator)) != NULL)
	{
		if (model_emission) collect_model_lights(iterator.index, object);
		if (!TEST_FLAG(mask, object->object.type)) continue;
		for (component = 0; component < (object->object.type == _object_type_vehicle ? 2 : 1); component++)
		{
			struct emitter_sample sample;
			if (emitter_sample(iterator.index, component, &sample))
				emitter_submit(iterator.index, component, sample, now);
		}
	}
	for (i = 0; i < model_light_count; i++)
		emitter_submit(model_lights[i].object, model_lights[i].component, model_lights[i].sample, now);
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && !emitters[i].seen)
			emitter_release(&emitters[i]);
}

void object_emitter_lighting_frame_end(void)
{
	int i;
	for (i = 0; i < EMITTER_LIGHTS; i++)
	{
		struct emitter_light *emitter = &emitters[i];
		if (!emitter->active)
			continue;
		if (!emitter_kind_enabled(emitter->kind))
			emitter_release(emitter);
		else if (emitter->connected && light_port_glow_set(emitter->light, NONE, &emitter_black, 0.0f))
		{
			light_disconnect_from_map(emitter->light);
			emitter->connected = FALSE;
		}
		emitter->rasterizer = NONE;
	}
}

void object_emitter_lighting_forget(void)
{
	memset(model_materials, 0, sizeof(model_materials));
	model_light_count = 0;
	ammo_counter_lighting_forget();
	needler_lighting_forget();
	authored_emitter_lighting_forget();
	ambient_emitter_lighting_forget();
	memset(emitters, 0, sizeof(emitters));
}

void object_emitter_lighting_window_begin(void)
{
	int i;
	for (i = 0; i < EMITTER_LIGHTS; i++)
		emitters[i].rasterizer = NONE;
}

void object_emitter_lighting_submitted(long light, long rasterizer)
{
	int i;
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && emitters[i].light == light && light != NONE)
		{
			emitters[i].rasterizer = rasterizer;
			plasma_occlusion_submit(light, rasterizer);
		}
}

int object_emitter_lighting_selected(long rasterizer)
{
	int i;
	if (rasterizer == NONE)
		return FALSE;
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && emitters[i].rasterizer == rasterizer && emitter_kind_enabled(emitters[i].kind))
			return TRUE;
	return FALSE;
}

float object_emitter_lighting_radius(long light, float radius)
{
	int i;
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && emitters[i].light == light && light != NONE && emitter_kind_enabled(emitters[i].kind))
			return MAX(radius, emitters[i].radius);
	return radius;
}

/* Attached glows can illuminate their owner without projecting
   its point-source silhouette. Other lights still shadow that same object. */
long object_emitter_lighting_shadow_owner(long light, struct plasma_shadow_source *shadow)
{
	int i;
	struct object_datum *source;
	shadow->emitter_object = NONE;
	shadow->excluded_wielder = NONE;
	shadow->exclude_emitter = FALSE;
	if (light == NONE) return NONE;
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && emitters[i].connected && emitters[i].light == light &&
			emitter_kind_enabled(emitters[i].kind))
		{
			source = object_try_and_get(emitters[i].object);
			if (!source) return NONE;
			shadow->emitter_object = emitters[i].object;
			if (emitters[i].kind == EMITTER_RADIOSITY)
			{
				shadow->exclude_emitter = TRUE;
				return NONE;
			}
			if (emitters[i].kind == EMITTER_AMMO_COUNTER)
			{
				long holder = source->object.parent_object_index;
				struct unit_datum *unit = unit_try_and_get(holder);
				/* The display remains a separate light even while the rifle fires. */
				shadow->exclude_emitter = TRUE;
				if (unit && unit->unit.player_index != NONE)
					shadow->excluded_wielder = holder;
				return NONE;
			}
			/* The equipped Needler and its wielder can still receive shadows
			   from other casters in the crystal glow. */
			if (emitters[i].kind == EMITTER_NEEDLER)
			{
				shadow->excluded_wielder = source->object.parent_object_index;
				return NONE;
			}
			if (!emitters[i].owner_unshadowed) return NONE;
			if (emitters[i].kind == EMITTER_FUEL_ROD && source->object.type == _object_type_weapon)
			{
				long holder = source->object.parent_object_index;
				struct unit_datum *unit = unit_try_and_get(holder);
				if (!unit || unit->object.type != _object_type_biped ||
					unit->unit.current_weapon_index < 0 || unit->unit.current_weapon_index >= MAXIMUM_WEAPONS_PER_UNIT ||
					unit_inventory_get_weapon(holder, unit->unit.current_weapon_index) != shadow->emitter_object) return NONE;
				return holder;
			}
			return shadow->emitter_object;
		}
	return NONE;
}

long object_emitter_lighting_occlusion_ignore(long light)
{
	int i;
	/* A luminous shield must not block its own point approximation. Other
	   scenery and machines still occlude it; bipeds/weapons are not blockers. */
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && (emitters[i].kind == 2 || emitters[i].kind == EMITTER_RADIOSITY) && emitters[i].light == light &&
			light != NONE && emitter_kind_enabled(emitters[i].kind))
			return emitters[i].object;
	return NONE;
}

int object_emitter_lighting_cone(long rasterizer, float axis[3], float origin[3], float *radius)
{
	int i;
	if (rasterizer == NONE)
		return FALSE;
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && (emitters[i].kind == EMITTER_AMMO_COUNTER || emitters[i].kind == EMITTER_NEEDLER) &&
			emitter_kind_enabled(emitters[i].kind) && emitters[i].rasterizer == rasterizer)
		{
			axis[0] = emitters[i].direction.i;
			axis[1] = emitters[i].direction.j;
			axis[2] = emitters[i].direction.k;
			origin[0] = emitters[i].position.x;
			origin[1] = emitters[i].position.y;
			origin[2] = emitters[i].position.z;
			*radius = emitters[i].radius;
			return emitters[i].kind == EMITTER_NEEDLER ? 2 : 1;
		}
	return FALSE;
}

int object_emitter_lighting_vehicle_occlusion(long light)
{
	int i;
	for (i = 0; i < EMITTER_LIGHTS; i++)
		if (emitters[i].active && emitters[i].kind == EMITTER_VEHICLE &&
			emitters[i].light == light && light != NONE && emitter_kind_enabled(EMITTER_VEHICLE))
			return TRUE;
	return FALSE;
}
