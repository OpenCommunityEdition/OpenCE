/* Short, render-owned light pulses. Successful shots only record identities;
   they never allocate engine lights or alter the weapon's authored effects. */
#include "cseries.h"
#include "objects/objects.h"
#include "objects/object_lights.h"
#include "items/weapons.h"
#include "items/weapon_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_datum_flags.h"
#include "modern_shadows.h"
#include "units/units.h"
#include "interface/first_person_weapons.h"
#include "render/render.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/players.h"
#include "tag_files/tag_files.h"
#include "muzzle_lighting.h"
#include "plasma_occlusion.h"
#include <string.h>

#include "lighting_config.h"
real render_interpolation_game_time_sec(long ticks);
long light_port_glow_definition_get(void);
boolean light_port_glow_set(long light, long owner, real_rgb_color const *color, real radius);
boolean light_port_glow_move(long light, real_point3d const *position);

static const struct muzzle_profile
{
	const char *tag;
	real_rgb_color color;
	real radius, duration;
	short triggers; /* bit mask; zero keeps the existing shared pulse */
	boolean vehicle_occlusion;
	const char *marker;
	real forward_offset;
} muzzle_profiles[] = {
	{"weapons\\assault rifle\\assault rifle", {1.0f, 0.65f, 0.25f}, 1.8f, 0.10f},
	{"weapons\\pistol\\pistol", {1.0f, 0.65f, 0.25f}, 1.8f, 0.12f},
	{"weapons\\shotgun\\shotgun", {1.0f, 0.55f, 0.18f}, 2.2f, 0.14f},
	{"weapons\\sniper rifle\\sniper rifle", {1.0f, 0.70f, 0.35f}, 2.0f, 0.12f},
	{"weapons\\plasma rifle\\plasma rifle", {0.15f, 0.75f, 1.0f}, 1.6f, 0.10f},
	{"weapons\\plasma pistol\\plasma pistol", {0.25f, 1.0f, 0.12f}, 1.6f, 0.12f},
	{"weapons\\needler\\mp_needler", {0.85f, 0.20f, 1.0f}, 1.3f, 0.09f},
	{"weapons\\needler\\needler", {0.85f, 0.20f, 1.0f}, 1.3f, 0.09f},
	{"weapons\\rocket launcher\\rocket launcher", {1.0f, 0.50f, 0.15f}, 2.0f, 0.14f},
	{"weapons\\flamethrower\\flamethrower", {1.0f, 0.40f, 0.10f}, 1.4f, 0.08f},
	/* The model-less turret weapon uses the vehicle's rendered muzzle marker.
	   A wider warm pulse lights the hull and ground without changing its flash. */
	{"vehicles\\warthog\\warthog gun", {1.0f, 0.75f, 0.35f}, 5.0f, 0.16f, 0, TRUE},
	/* Separate triggers retain both pulses when the tank fires both guns.
	   The cannon flash is ahead of its projectile marker; move the coaxial
	   source just beyond its barrel so the vehicle can occlude it correctly. */
	{"vehicles\\scorpion\\scorpion cannon", {1.0f, 0.78f, 0.42f}, 7.0f, 0.22f, 1, TRUE, "cannon flash", 0.0f},
	{"vehicles\\scorpion\\scorpion cannon", {1.0f, 0.75f, 0.35f}, 5.0f, 0.12f, 2, TRUE, "secondary trigger", 0.08f},
};
enum { MUZZLE_LIGHTS = 8 };
static struct muzzle_pulse
{
	int active, connected, profile, pending;
	long weapon, owner, light, rasterizer, shot_tick;
	short trigger;
	real start, radius, duration;
} pulses[MUZZLE_LIGHTS];
static const real_rgb_color muzzle_black = {0, 0, 0};

/* Zero slope at both ends, evaluated at render time rather than tick count. */
static real muzzle_envelope(real age, real duration)
{
	real t = PIN(age / duration, 0.0f, 1.0f);
	return (1.0f - t) * (1.0f - t) * (1.0f + 2.0f * t);
}

static void muzzle_release(struct muzzle_pulse *pulse)
{
	if (pulse->active && pulse->light != NONE &&
		light_port_glow_set(pulse->light, NONE, &muzzle_black, 0.0f))
		light_delete(pulse->light);
	memset(pulse, 0, sizeof(*pulse));
}

void muzzle_lighting_shot(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon;
	const char *name;
	struct muzzle_pulse *pulse;
	int i, profile, slot = NONE;
	if (!lighting_config_boolean("display.muzzle_lighting") || trigger_index < 0 || trigger_index > 1)
		return;
	weapon = weapon_try_and_get(weapon_index);
	if (!weapon || !unit_try_and_get(weapon->object.parent_object_index))
		return;
	name = tag_get_name(weapon->definition_index);
	if (!name)
		return;
	for (profile = 0; profile < NUMBEROF(muzzle_profiles); profile++)
		if (!strcmp(name, muzzle_profiles[profile].tag) &&
			(!muzzle_profiles[profile].triggers || TEST_FLAG(muzzle_profiles[profile].triggers, trigger_index)))
			break;
	if (profile == NUMBEROF(muzzle_profiles))
		return; /* unfamiliar custom weapons retain their authored effects */
	for (i = 0; i < MUZZLE_LIGHTS; i++)
	{
		if (pulses[i].active && pulses[i].weapon == weapon_index &&
			(!muzzle_profiles[profile].triggers || pulses[i].trigger == trigger_index))
		{
			slot = i;
			break;
		}
		if (!pulses[i].active && slot == NONE)
			slot = i;
	}
	if (slot == NONE)
		return; /* never evict a fading light to admit another */
	pulse = &pulses[slot];
	if (pulse->active && pulse->shot_tick == game_time_get() && pulse->trigger == trigger_index)
		return;
	if (!pulse->active)
	{
		pulse->light = pulse->rasterizer = NONE;
		pulse->connected = FALSE;
	}
	pulse->active = pulse->pending = TRUE;
	pulse->weapon = weapon_index;
	pulse->owner = weapon->object.parent_object_index;
	pulse->shot_tick = game_time_get();
	pulse->trigger = trigger_index;
	pulse->profile = profile;
	pulse->radius = muzzle_profiles[profile].radius;
	pulse->duration = muzzle_profiles[profile].duration;
	if (!strcmp(name, "weapons\\plasma pistol\\plasma pistol") && trigger_index == 1)
	{
		pulse->radius = 2.2f;
		pulse->duration = 0.16f;
	}
}

static int muzzle_position(struct muzzle_pulse *pulse, real_point3d *position)
{
	struct weapon_datum *weapon = weapon_try_and_get(pulse->weapon);
	struct unit_datum *unit = unit_try_and_get(pulse->owner);
	struct object_marker marker;
	const char *name = pulse->trigger ? "secondary trigger" : "primary trigger";
	short player;
	real_vector3d forward, up;
	const struct muzzle_profile *profile = &muzzle_profiles[pulse->profile];
	if (!weapon || !unit || weapon->object.parent_object_index != pulse->owner ||
		unit->unit.current_weapon_index < 0 || unit->unit.current_weapon_index >= MAXIMUM_WEAPONS_PER_UNIT ||
		unit_inventory_get_weapon(pulse->owner, unit->unit.current_weapon_index) != pulse->weapon)
		return FALSE;
	if (profile->marker)
		name = profile->marker;
	/* Shoulder cameras retain FP poses for sounds and transitions. */
	if ((director_get_perspective(render.local_player_index) == _director_perspective_third_person) ||
		!first_person_weapon_adjust_light(pulse->weapon, name, position, &forward, &up))
	{
		long object = TEST_FLAG(weapon->object.flags, _object_invisible_bit) ? pulse->owner : pulse->weapon;
		if (object_get(object)->object.node_matrices.size < sizeof(real_matrix4x3) ||
			!object_get_marker_by_name(object, name, &marker, 1))
			return FALSE;
		*position = marker.matrix.position;
		forward = marker.matrix.forward;
	}
	if (profile->forward_offset != 0.0f)
	{
		position->x += forward.i * profile->forward_offset;
		position->y += forward.j * profile->forward_offset;
		position->z += forward.k * profile->forward_offset;
	}
	for (player = local_player_get_next(NONE); player != NONE; player = local_player_get_next(player))
	{
		const struct observer_result *camera = observer_get_camera(player);
		if (camera && distance3d(position, &camera->position) <= 25.0f)
			return TRUE;
	}
	return FALSE;
}

void muzzle_lighting_update(void)
{
	int i;
	real now = render_interpolation_game_time_sec(game_time_get());
	for (i = 0; i < MUZZLE_LIGHTS; i++)
	{
		struct muzzle_pulse *pulse = &pulses[i];
		real_point3d position;
		real_rgb_color color;
		real strength;
		long definition;
		if (!pulse->active)
			continue;
		if (!lighting_config_boolean("display.muzzle_lighting") || game_time_get() < pulse->shot_tick ||
			(pulse->pending && game_time_get() - pulse->shot_tick > 2) ||
			!muzzle_position(pulse, &position))
		{
			muzzle_release(pulse);
			continue;
		}
		if (pulse->pending)
		{
			pulse->start = now;
			pulse->pending = FALSE;
		}
		strength = muzzle_envelope(now - pulse->start, pulse->duration);
		if (now < pulse->start || strength <= 0.0f)
		{
			muzzle_release(pulse);
			continue;
		}
		color = muzzle_profiles[pulse->profile].color;
		color.red *= strength;
		color.green *= strength;
		color.blue *= strength;
		if (pulse->light == NONE)
		{
			definition = light_port_glow_definition_get();
			if (definition != NONE)
				pulse->light = light_new_unattached(definition, NONE, 0, &position, global_forward3d, 0.0f);
		}
		if (!light_port_glow_set(pulse->light, NONE, &color, pulse->radius) ||
			!light_port_glow_move(pulse->light, &position))
		{
			muzzle_release(pulse);
			continue;
		}
		pulse->connected = TRUE;
	}
}

void muzzle_lighting_frame_end(void)
{
	int i;
	for (i = 0; i < MUZZLE_LIGHTS; i++)
	{
		struct muzzle_pulse *pulse = &pulses[i];
		if (!pulse->active)
			continue;
		if (!lighting_config_boolean("display.muzzle_lighting"))
			muzzle_release(pulse);
		else if (pulse->connected && light_port_glow_set(pulse->light, NONE, &muzzle_black, 0.0f))
		{
			light_disconnect_from_map(pulse->light);
			pulse->connected = FALSE;
		}
		pulse->rasterizer = NONE;
	}
}

/* Projectile damage ownership names the unit. Shadows also need the actual gun. */
static struct launch_source
{
	long object, weapon, plasma_shooter;
} launch_sources[MAXIMUM_OBJECTS_PER_MAP];

static struct
{
	long light, weapon, shooter;
} weapon_flashes[MAXIMUM_LIGHTS_PER_MAP];

static int plasma_weapon(struct weapon_datum const *weapon)
{
	short type = weapon_definition_get(weapon->definition_index)->weapon.weapon_type;
	return type == _weapon_type_plasma_pistol || type == _weapon_type_plasma_rifle;
}

static int plasma_afterglow(struct weapon_datum const *weapon)
{
	int i;
	if (weapon->weapon.heat > 0.f) return TRUE;
	for (i = 0; i < NUMBEROF(weapon->weapon.triggers); i++)
		if (weapon->weapon.triggers[i].illumination > 0.f) return TRUE;
	return FALSE;
}

void muzzle_lighting_projectile_created(long projectile, long weapon)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(projectile);
	struct weapon_datum *gun;
	if (slot >= MAXIMUM_OBJECTS_PER_MAP || !modern_shadows_enabled()) return;
	launch_sources[slot].object = projectile;
	launch_sources[slot].weapon = weapon;
	gun = weapon_try_and_get(weapon);
	launch_sources[slot].plasma_shooter = gun && plasma_weapon(gun) &&
		object_try_and_get_and_verify_type(gun->object.parent_object_index, _object_mask_biped)
		? gun->object.parent_object_index : NONE;
	if (launch_sources[slot].plasma_shooter != NONE)
	{
		/* The gun's own flash can keep fading after it is dropped. */
		long gun_slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(weapon);
		launch_sources[gun_slot] = launch_sources[slot];
		launch_sources[gun_slot].object = weapon;
	}
}

/* Charge and recovery are trigger states. A weapon can leave its recoil
   animation while its own attachment is still lighting the shooter. */
static int weapon_emitting_during_fire(struct weapon_datum const *weapon)
{
	int i;
	if (weapon->weapon.state == _weapon_state_primary_recoil || weapon->weapon.state == _weapon_state_secondary_recoil ||
		TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit)) return TRUE;
	for (i = 0; i < NUMBEROF(weapon->weapon.triggers); i++)
	{
		/* A single tap can return to idle while the muzzle light is fading. */
		if (weapon->weapon.triggers[i].illumination > 0.f) return TRUE;
		switch (weapon->weapon.triggers[i].state)
		{
		case _trigger_idle:
			/* Automatic triggers return to idle between rounds. */
			if (weapon->weapon.triggers[i].rate_of_fire > 0.0f) return TRUE;
			break;
		case _trigger_overloading:
		case _trigger_charging:
		case _trigger_charged:
		case _trigger_spewing:
		case _trigger_recovering:
			return TRUE;
		}
	}
	return FALSE;
}

/* An impact light may be mounted on the target, or live on after the bolt
   disappears. A muzzle flash can likewise outlive the gun's attachment. */
void muzzle_lighting_effect_light(long light, long owner, long mount)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(light);
	long launch = DATUM_INDEX_TO_ABSOLUTE_INDEX(owner);
	struct weapon_datum *weapon;
	if (slot >= MAXIMUM_LIGHTS_PER_MAP || !modern_shadows_enabled()) return;
	if (launch < MAXIMUM_OBJECTS_PER_MAP && launch_sources[launch].object == owner &&
		launch_sources[launch].plasma_shooter != NONE)
	{
		weapon_flashes[slot].weapon = launch_sources[launch].weapon;
		weapon_flashes[slot].shooter = launch_sources[launch].plasma_shooter;
	}
	else
	{
		weapon = weapon_try_and_get(mount);
		if (!weapon || object_try_and_get_and_verify_type(weapon->object.parent_object_index, _object_mask_vehicle)) return;
		if (!plasma_weapon(weapon) && weapon->object.parent_object_index == owner &&
			weapon->weapon.game_time_last_fired != game_time_get() && !weapon_emitting_during_fire(weapon)) return;
		/* A weapon struck by someone else's effect is just its mount. */
		weapon_flashes[slot].weapon = NONE;
		weapon_flashes[slot].shooter = NONE;
		if (weapon->object.parent_object_index == owner &&
			object_try_and_get_and_verify_type(owner, _object_mask_biped))
		{
			weapon_flashes[slot].weapon = mount;
			weapon_flashes[slot].shooter = owner;
		}
	}
	weapon_flashes[slot].light = light;
}

static long launching_weapon(long object, long *excluded_shooter)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(object);
	struct projectile_datum *projectile;
	struct weapon_datum *weapon;
	real reach;
	if (slot >= MAXIMUM_OBJECTS_PER_MAP || launch_sources[slot].object != object) return NONE;
	/* A bolt keeps its original source even after the shooter switches weapons. */
	if (launch_sources[slot].plasma_shooter != NONE)
	{
		*excluded_shooter = launch_sources[slot].plasma_shooter;
		return launch_sources[slot].weapon;
	}
	projectile = (struct projectile_datum *)object_try_and_get_and_verify_type(object, _object_mask_projectile);
	weapon = weapon_try_and_get(launch_sources[slot].weapon);
	if (!projectile || !weapon || weapon->object.parent_object_index != projectile->object.owner_object_index ||
		!object_try_and_get_and_verify_type(weapon->object.parent_object_index, _object_mask_biped)) return NONE;
	reach = weapon->object.bounding_sphere_radius + projectile->object.bounding_sphere_radius;
	if (projectile->projectile.odometer > 2.f * reach ||
		distance_squared3d(&projectile->object.bounding_sphere_center, &weapon->object.bounding_sphere_center) > reach * reach)
		return NONE;
	return launch_sources[slot].weapon;
}

void muzzle_lighting_forget(void)
{
	memset(pulses, 0, sizeof(pulses));
	memset(launch_sources, 0xff, sizeof(launch_sources));
	memset(weapon_flashes, 0xff, sizeof(weapon_flashes));
}

void muzzle_lighting_window_begin(void)
{
	int i;
	for (i = 0; i < MUZZLE_LIGHTS; i++)
		pulses[i].rasterizer = NONE;
}

void muzzle_lighting_submitted(long light_index, long rasterizer_index)
{
	int i;
	for (i = 0; i < MUZZLE_LIGHTS; i++)
		if (pulses[i].active && pulses[i].light == light_index)
		{
			pulses[i].rasterizer = rasterizer_index;
			plasma_occlusion_submit(light_index, rasterizer_index);
		}
}

int muzzle_lighting_selected(long rasterizer_index)
{
	int i;
	if (!lighting_config_boolean("display.muzzle_lighting") || rasterizer_index == NONE)
		return FALSE;
	for (i = 0; i < MUZZLE_LIGHTS; i++)
		if (pulses[i].active && pulses[i].rasterizer == rasterizer_index)
			return TRUE;
	return FALSE;
}

float muzzle_lighting_radius(long light_index, float radius)
{
	int i;
	if (!lighting_config_boolean("display.muzzle_lighting"))
		return radius;
	for (i = 0; i < MUZZLE_LIGHTS; i++)
		if (pulses[i].active && pulses[i].light == light_index)
			return MAX(radius, pulses[i].radius);
	return radius;
}

static long biped_trigger_light_weapon(long light, long biped)
{
	struct unit_datum *unit = object_try_and_get_and_verify_type(biped, _object_mask_biped);
	int i;
	if (!unit || unit->unit.current_weapon_index < 0 || unit->unit.current_weapon_index >= MAXIMUM_WEAPONS_PER_UNIT)
		return NONE;
	for (i = 0; i < MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT; i++)
	{
		const char *marker;
		long equipped;
		struct weapon_datum *weapon;
		if (unit->object.attachment_types[i] != _object_attachment_type_light ||
			unit->object.attachment_indices[i] != light) continue;
		marker = object_get_attachment_marker_name(biped, i);
		if (!marker || (strcmp(marker, "primary trigger") && strcmp(marker, "secondary trigger"))) return NONE;
		/* An integral weapon uses its biped's trigger marker as its muzzle. */
		equipped = unit_inventory_get_weapon(biped, unit->unit.current_weapon_index);
		weapon = weapon_try_and_get(equipped);
		if (weapon && weapon->object.parent_object_index == biped &&
			weapon_definition_get(weapon->definition_index)->object.model.index == NONE)
			return equipped;
	}
	return NONE;
}

/* The authored flash can outlive recoil and its trigger's recovery state.
   Its attachment still identifies the emitting weapon for the light's lifetime. */
long muzzle_lighting_shadow_caster(long light, long emitter_object,
	long *excluded_shooter, long *collision_owner)
{
	struct weapon_datum *weapon;
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(light);
	int i;
	*excluded_shooter = NONE;
	*collision_owner = NONE;
	if (light == NONE) return NONE;
	if (slot < MAXIMUM_LIGHTS_PER_MAP && weapon_flashes[slot].light == light)
	{
		*excluded_shooter = weapon_flashes[slot].shooter;
		return weapon_flashes[slot].weapon;
	}
	/* Authored weapon attachments and generated glows also run when muzzle
	   pulses are disabled. Use the weapon's actual firing state for those. */
	if (emitter_object == NONE) emitter_object = light_port_emitter_object(light);
	if (emitter_object != NONE)
	{
		weapon = weapon_try_and_get(emitter_object);
		if (!weapon)
		{
			long equipped = biped_trigger_light_weapon(light, emitter_object);
			if (equipped == NONE) return launching_weapon(emitter_object, excluded_shooter);
			*excluded_shooter = emitter_object;
			return equipped;
		}
		if (plasma_weapon(weapon) &&
			!object_try_and_get_and_verify_type(weapon->object.parent_object_index, _object_mask_vehicle))
		{
			if (object_try_and_get_and_verify_type(weapon->object.parent_object_index, _object_mask_biped))
				*excluded_shooter = weapon->object.parent_object_index;
			else if (weapon->object.parent_object_index == NONE && plasma_afterglow(weapon))
			{
				struct launch_source const *last = &launch_sources[DATUM_INDEX_TO_ABSOLUTE_INDEX(emitter_object)];
				if (last->object == emitter_object) *excluded_shooter = last->plasma_shooter;
			}
			return emitter_object;
		}
		if (weapon_emitting_during_fire(weapon))
		{
			/* Authored firing lights on a mounted weapon use the same chassis as a generated turret pulse. */
			if (object_try_and_get_and_verify_type(weapon->object.parent_object_index, _object_mask_vehicle))
			{
				*collision_owner = weapon->object.parent_object_index;
				return emitter_object;
			}
			if (!object_try_and_get_and_verify_type(weapon->object.parent_object_index, _object_mask_biped)) return NONE;
			*excluded_shooter = weapon->object.parent_object_index;
			return emitter_object;
		}
		return NONE;
	}
	if (!lighting_config_boolean("display.muzzle_lighting")) return NONE;
	for (i = 0; i < MUZZLE_LIGHTS; i++)
	{
		struct muzzle_pulse const *pulse = &pulses[i];
		if (!pulse->active || pulse->light != light) continue;
		if (muzzle_profiles[pulse->profile].vehicle_occlusion)
		{
			if (!object_try_and_get_and_verify_type(pulse->owner, _object_mask_vehicle)) return NONE;
			*collision_owner = pulse->owner;
			return pulse->weapon;
		}
		weapon = weapon_try_and_get(pulse->weapon);
		if (weapon && weapon->object.parent_object_index == pulse->owner &&
			object_try_and_get_and_verify_type(pulse->owner, _object_mask_biped))
		{
			*excluded_shooter = pulse->owner;
			return pulse->weapon;
		}
		break;
	}
	return NONE;
}

int muzzle_lighting_vehicle_occlusion(long light)
{
	int i;
	if (light == NONE || !lighting_config_boolean("display.muzzle_lighting"))
		return FALSE;
	for (i = 0; i < MUZZLE_LIGHTS; i++)
		if (pulses[i].active && pulses[i].light == light &&
			muzzle_profiles[pulses[i].profile].vehicle_occlusion)
			return TRUE;
	return FALSE;
}
