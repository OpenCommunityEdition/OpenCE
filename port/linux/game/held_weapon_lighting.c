/* SPDX-FileCopyrightText: chestahh (GulchCE)
   SPDX-License-Identifier: AGPL-3.0-or-later OR GPL-3.0-or-later
   Retain this credit and provenance when redistributing copies or modifications.
   Original OpenCE port: https://github.com/chestahh/GulchCE/tree/035f47bb8fc682675456323dbb3095b506502ec6 */

/* The rendered poses and materials of the assault rifle display and Needler
   crystals. The object emitter pool owns their lights. */
#include "cseries.h"
#include <xtl.h>
#include "objects/objects.h"
#include "items/weapons.h"
#include "units/units.h"
#include "interface/first_person_weapons.h"
#include "render/render.h"
#include "camera/director.h"
#include "held_weapon_lighting.h"
#include "shaders/shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include <string.h>

#include "lighting_config.h"

/* Returns the world (1) or first-person (2) pose of the equipped weapon. */
static int held_weapon_marker(long index, const char *weapon_name, const char *marker_name,
	real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	struct weapon_datum *weapon;
	struct unit_datum *unit;
	struct object_marker marker;
	const char *name;

	weapon = weapon_try_and_get(index);
	if (!weapon || TEST_FLAG(weapon->object.flags, _object_invisible_bit))
		return FALSE;
	name = tag_get_name(weapon->definition_index);
	if (!name || strcmp(name, weapon_name))
		return FALSE;
	unit = unit_try_and_get(weapon->object.parent_object_index);
	if (!unit || TEST_FLAG(unit->object.flags, _object_invisible_bit) ||
		unit->unit.current_weapon_index < 0 || unit->unit.current_weapon_index >= MAXIMUM_WEAPONS_PER_UNIT ||
		unit_inventory_get_weapon(weapon->object.parent_object_index, unit->unit.current_weapon_index) != index)
		return FALSE;
	/* Shoulder cameras retain first-person poses for sounds and transitions. */
	if (director_get_perspective(render.local_player_index) != _director_perspective_third_person &&
		first_person_weapon_adjust_light(index, marker_name, position, forward, up))
		return 2;
	if (weapon->object.node_matrices.size < sizeof(real_matrix4x3) ||
		!object_get_marker_by_name(index, marker_name, &marker, 1))
		return FALSE;
	*position = marker.matrix.position;
	*forward = marker.matrix.forward;
	*up = marker.matrix.up;
	return 1;
}

int ammo_counter_lighting_position(long index, real_point3d *position, real_vector3d *direction)
{
	real_vector3d forward, up;
	real height;
	int pose;

	if (!lighting_config_boolean("display.ammo_counter_lighting"))
		return FALSE;
	pose = held_weapon_marker(index, "weapons\\assault rifle\\assault rifle", "primary trigger",
		position, &forward, &up);
	if (!pose)
		return FALSE;
	/* The first-person muzzle sits .002744 units higher than the world muzzle. */
	height = pose == 2 ? 0.025f : 0.027744f;
	/* Broad rear/up-facing emission approximates the sloped display surface.
	   Derive it from the rendered weapon basis, never world up. */
	direction->i = -0.8f * forward.i + 0.6f * up.i;
	direction->j = -0.8f * forward.j + 0.6f * up.j;
	direction->k = -0.8f * forward.k + 0.6f * up.k;
	position->x += -0.18f * forward.i + height * up.i;
	position->y += -0.18f * forward.j + height * up.j;
	position->z += -0.18f * forward.k + height * up.k;
	return pose;
}

/* Cache only within a loaded map; the emitter lifecycle clears this pointer. */
static struct shader *ammo_counter_screen;
static int ammo_counter_screen_checked;
static int ammo_counter_draw_active;
static unsigned long ammo_counter_draw_output;

void ammo_counter_lighting_forget(void)
{
	ammo_counter_screen = NULL;
	ammo_counter_screen_checked = FALSE;
	ammo_counter_draw_active = FALSE;
}

static int ammo_counter_is_screen(struct shader *shader)
{
	long index;
	if (!lighting_config_boolean("display.ammo_counter_lighting"))
		return FALSE;
	if (!ammo_counter_screen_checked)
	{
		index = tag_loaded('soso', "weapons\\assault rifle\\fp\\shaders\\display");
		ammo_counter_screen = index == NONE ? NULL : shader_definition_get(index);
		ammo_counter_screen_checked = TRUE;
	}
	return shader && shader == ammo_counter_screen;
}

void ammo_counter_lighting_screen(struct shader *shader, real_rgb_color *color)
{
	if (!ammo_counter_is_screen(shader))
		return;
	/* The authored multipurpose-map mask confines emission to the screen.
	   Both stock AR models share this shader; retain any brighter animation. */
	color->red = MAX(color->red, 0.45f);
	color->green = MAX(color->green, 1.0f);
	color->blue = MAX(color->blue, 1.0f);
}

/* Colour constants are already saturated. Boost the completed display RGB
   before fog, confined to this material in either model. Restore the exact
   output after drawing so other materials and views remain unchanged. */
void ammo_counter_lighting_draw_begin(struct shader *shader, unsigned long output)
{
	if (!ammo_counter_is_screen(shader) || (output & 0x38000UL))
		return;
	ammo_counter_draw_output = output;
	ammo_counter_draw_active = TRUE;
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSRGBOUTPUTS7, output | 0x10000UL);
}

void ammo_counter_lighting_draw_end(void)
{
	if (ammo_counter_draw_active)
	{
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSRGBOUTPUTS7, ammo_counter_draw_output);
		ammo_counter_draw_active = FALSE;
	}
}

int needler_lighting_position(long index, real_point3d *position, real_vector3d *direction)
{
	real_vector3d forward;

	if (!lighting_config_boolean("display.needler_lighting"))
		return FALSE;
	/* Both models' smoke markers sit in the needle cluster. */
	return held_weapon_marker(index, "weapons\\needler\\needler", "smoke",
		position, &forward, direction) != 0;
}

/* Cache only within a loaded map; the emitter lifecycle clears this pointer. */
static struct shader *needler_material;
static int needler_material_checked;
static struct shader *needler_core, *needler_world_crystals;
static int needler_crystals_checked;

void needler_lighting_forget(void)
{
	needler_material = NULL;
	needler_core = needler_world_crystals = NULL;
	needler_crystals_checked = FALSE;
	needler_material_checked = FALSE;
}

void needler_lighting_material(struct shader *shader, real_rgb_color *color)
{
	long index;
	if (!lighting_config_boolean("display.needler_lighting"))
		return;
	if (!needler_material_checked)
	{
		index = tag_loaded('soso', "weapons\\needler\\shaders\\needler dull");
		needler_material = index == NONE ? NULL : shader_definition_get(index);
		needler_material_checked = TRUE;
	}
	if (!shader || shader != needler_material)
		return;
	/* Both models share the dull needle material and its authored mask.
	   Retain the transparent crystal layers and any brighter animation. */
	color->red = MAX(color->red, 1.0f);
	color->green = MAX(color->green, 0.30f);
	color->blue = MAX(color->blue, 0.85f);
}

/* Boost only the authored crystal colour stage, before fog. Alpha, texture
   masks, blending and camouflage remain controlled by the stock shader. */
void needler_lighting_transparent(struct shader *shader, struct pixel_shader_definition *pixel, int stages)
{
	long index;
	unsigned long *output;
	if (!lighting_config_boolean("display.needler_lighting") || stages < 1 || stages > 8)
		return;
	if (!needler_crystals_checked)
	{
		index = tag_loaded('sotr', "weapons\\needler\\shaders\\needler core");
		needler_core = index == NONE ? NULL : shader_definition_get(index);
		index = tag_loaded('schi', "weapons\\needler\\shaders\\needler luminous 3p");
		needler_world_crystals = index == NONE ? NULL : shader_definition_get(index);
		needler_crystals_checked = TRUE;
	}
	if (!shader || (shader != needler_core && shader != needler_world_crystals))
		return;
	output = &pixel->rgb_outputs[stages - 1];
	/* NV2A output mapping 0x10 (bits 12+) doubles RGB, with normal clamping.
	   Leave custom biased/scaled stages alone rather than replacing them. */
	if ((*output & 0x38000UL) == 0)
		*output |= 0x10000UL;
}
