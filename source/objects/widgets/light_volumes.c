/*
LIGHT_VOLUMES.C

symbols in this file:
001243A0 0040:
	_light_volumes_initialize (0000)
001243E0 0010:
	_light_volumes_dispose (0000)
001243F0 0020:
	_light_volumes_initialize_for_new_map (0000)
00124410 0020:
	_light_volumes_dispose_from_old_map (0000)
00124430 0040:
	_light_volume_new (0000)
00124470 0020:
	_light_volume_delete (0000)
00124490 0210:
	_light_volume_interpolate_frames (0000)
001246A0 0030:
	_pow1 (0000)
001246D0 0390:
	_light_volume_render (0000)
00124A60 0110:
	_light_volume_submit (0000)
002891A0 0027:
	??_C@_0CH@EHOFEIKK@light_volume_globals?4light_volum@ (0000)
002891C8 002f:
	??_C@_0CP@PLPCECFN@c?3?2halo?2SOURCE?2objects?2widgets?2l@ (0000)
002891F8 000e:
	??_C@_0O@BAADBFJE@light?5volumes?$AA@ (0000)
00456D90 00b4:
	_light_volume_globals (0000)
*/

/* ---------- headers */

#include "objects/widgets/light_volumes.h"

#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_color_conversion.h"
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "game/game.h" /* port: game_connection */
#include "interface/first_person_weapons.h" /* port: the viewmodel's markers */
#include "objects/objects.h"
#include "objects/light_definitions.h" /* port: mounted projectile lights */
#include "game/game_globals.h" /* port: projectile impact damage */
#include "items/projectile_definitions.h" /* port: plasma flight glow */
#include "objects/damage_effect_definitions.h" /* port: plasma damage category */
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "saved games/game_state.h"
#include "shaders/shaders.h"

/* ---------- constants */

/* port: the rasterizer's stencil modes (rasterizer_xbox.c). A first-person
model marks its pixels. */
enum
{
	RASTERIZER_STENCIL_MODE_REJECT = 2,
	RASTERIZER_STENCIL_MODE_ACCEPT = 3
};

/* ---------- macros */

#define light_volume_get(light_volume_index) \
	((struct light_volume_datum *)datum_get(light_volume_globals.light_volume_data, (light_volume_index)))

/* ---------- prototypes */

static struct light_volume_frame *light_volume_interpolate_frames(
	struct light_volume_definition *definition,
	long object_index);
static real pow1(
	real value,
	real exponent);
static boolean light_volume_marker(
	long object_index,
	char const *marker_name,
	struct object_marker *marker);

/* port: rasterizer_xbox.c */
short rasterizer_get_stencil_mode(
	void);
void rasterizer_set_stencil_mode(
	long stencil_mode);

/* ---------- globals */

static struct light_volume_globals light_volume_globals = {0};

/* ---------- public code */

void light_volumes_initialize(
	void)
{
	light_volume_globals.light_volume_data = game_state_data_new("light volumes", HALO_PORT_MAXIMUM_LIGHT_VOLUMES, 8);
	if (!light_volume_globals.light_volume_data)
	{
		display_assert(
			"light_volume_globals.light_volume_data",
			"c:\\halo\\SOURCE\\objects\\widgets\\light_volumes.c",
			44,
			TRUE);
		system_exit(-1);
	}

	return;
}

void light_volumes_dispose(
	void)
{
	return;
}

void light_volumes_initialize_for_new_map(
	void)
{
	if (light_volume_globals.light_volume_data)
		data_make_valid(light_volume_globals.light_volume_data);

	return;
}

void light_volumes_dispose_from_old_map(
	void)
{
	if (light_volume_globals.light_volume_data)
		data_make_invalid(light_volume_globals.light_volume_data);

	return;
}

long light_volume_new(
	long definition_index)
{
	long light_volume_index = datum_new(light_volume_globals.light_volume_data);

	if (light_volume_index != NONE)
		light_volume_get(light_volume_index)->definition_index = definition_index;

	return light_volume_index;
}

void light_volume_delete(
	long light_volume_index)
{
	if (light_volume_index != NONE)
		datum_delete(light_volume_globals.light_volume_data, light_volume_index);

	return;
}

/* ---------- private code */

static struct light_volume_frame *light_volume_interpolate_frames(
	struct light_volume_definition *definition,
	long object_index)
{
	real function_value;
	struct light_volume_frame *result;

	match_assert(
		"c:\\halo\\SOURCE\\objects\\widgets\\light_volumes.c",
		110,
		definition);

	result = TAG_BLOCK_GET_ELEMENT(
		&definition->frames,
		0,
		struct light_volume_frame);

	if (definition->frames.count > 1)
	{
		struct light_volume_frame *frame0;
		struct light_volume_frame *frame1;
		real inverse_function_value;

		frame0 = TAG_BLOCK_GET_ELEMENT(
			&definition->frames,
			0,
			struct light_volume_frame);
		frame1 = TAG_BLOCK_GET_ELEMENT(
			&definition->frames,
			0,
			struct light_volume_frame);

		if (object_get_function_value(
			object_index,
			definition->frame_animation_source - 1,
			&function_value))
		{
			result = &light_volume_globals.frame_storage;
			inverse_function_value = 1.0f - function_value;

			light_volume_globals.frame_storage.offset_from_marker =
				frame0->offset_from_marker * inverse_function_value + frame1->offset_from_marker * function_value;
			light_volume_globals.frame_storage.offset_exponent =
				frame0->offset_exponent * inverse_function_value + frame1->offset_exponent * function_value;
			light_volume_globals.frame_storage.length =
				frame0->length * inverse_function_value + frame1->length * function_value;
			light_volume_globals.frame_storage.radius_hither =
				frame0->radius_hither * inverse_function_value + frame1->radius_hither * function_value;
			light_volume_globals.frame_storage.radius_yon =
				frame0->radius_yon * inverse_function_value + frame1->radius_yon * function_value;
			light_volume_globals.frame_storage.radius_exponent =
				frame0->radius_exponent * inverse_function_value + frame1->radius_exponent * function_value;
			light_volume_globals.frame_storage.color_hither.alpha =
				frame0->color_hither.alpha * inverse_function_value + frame1->color_hither.alpha * function_value;
			light_volume_globals.frame_storage.color_hither.red =
				frame0->color_hither.red * inverse_function_value + frame1->color_hither.red * function_value;
			light_volume_globals.frame_storage.color_hither.green =
				frame0->color_hither.green * inverse_function_value + frame1->color_hither.green * function_value;
			light_volume_globals.frame_storage.color_hither.blue =
				frame0->color_hither.blue * inverse_function_value + frame1->color_hither.blue * function_value;
			light_volume_globals.frame_storage.color_yon.alpha =
				frame0->color_yon.alpha * inverse_function_value + frame1->color_yon.alpha * function_value;
			light_volume_globals.frame_storage.color_yon.red =
				frame0->color_yon.red * inverse_function_value + frame1->color_yon.red * function_value;
			light_volume_globals.frame_storage.color_yon.green =
				frame0->color_yon.green * inverse_function_value + frame1->color_yon.green * function_value;
			light_volume_globals.frame_storage.color_yon.blue =
				frame0->color_yon.blue * inverse_function_value + frame1->color_yon.blue * function_value;
			light_volume_globals.frame_storage.color_exponent =
				frame0->color_exponent * inverse_function_value + frame1->color_exponent * function_value;
			light_volume_globals.frame_storage.brightness_exponent =
				frame0->brightness_exponent * inverse_function_value + frame1->brightness_exponent * function_value;
		}
	}
	else
	{
		result = TAG_BLOCK_GET_ELEMENT(
			&definition->frames,
			0,
			struct light_volume_frame);
	}

	return result;
}

static real pow1(
	real value,
	real exponent)
{
	return exponent != 1.f ? pow(value, exponent) : value;
}

/* port: where a volume is drawn. The local player's own weapon, in a match,
is on the viewmodel, which follows the view every frame (TRUE). Anything
else, and anything in campaign, is on the object, whose pose is the frame's
(render_interpolation.c). */
static boolean light_volume_marker(
	long object_index,
	char const *marker_name,
	struct object_marker *marker)
{
	if (game_connection() != _game_connection_local &&
		first_person_weapon_get_marker_by_name_render(object_index, marker_name, marker, 1) > 0)
	{
		return TRUE;
	}
	object_get_marker_by_name(object_index, marker_name, marker, 1);
	return FALSE;
}

/* port: mounted energy bolts carry both a light volume and a light attachment.
   Use their authored light even when dynamic projectile lighting is off. */
static boolean projectile_light_volume_has_bloom(long object_index)
{
	enum { mounted_weapon_damage_category = 8, plasma_damage_category = 10 }; /* damage.c */
	struct object_datum *object;
	struct projectile_definition *projectile;
	struct tag_reference const *impact;
	short category;
	long i;

	if (!halo_screen_bloom_active())
		return FALSE;
	object = object_try_and_get(object_index);
	if (!object || object->object.type != _object_type_projectile)
		return FALSE;
	projectile = projectile_definition_get(object->definition_index);
	impact = &projectile->projectile.impact_damage;
	if (impact->index == NONE || impact->group_tag != DAMAGE_EFFECT_DEFINITION_TAG)
		return FALSE;
	category = damage_effect_definition_get(impact->index)->damage.category;
	if (category == plasma_damage_category)
		return TRUE;
	if (category != mounted_weapon_damage_category)
		return FALSE;

	for (i = 0; i < projectile->object.attachments.count; i++)
	{
		struct object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(
			&projectile->object.attachments, i, struct object_attachment_definition);
		if (attachment->type.group_tag == LIGHT_DEFINITION_TAG && attachment->type.index != NONE)
			return TRUE;
	}
	return FALSE;
}

void light_volume_render(
	long object_index,
	long light_volume_index)
{
	if (object_index != NONE && light_volume_index != NONE)
	{
		struct light_volume_datum *light_volume = light_volume_get(light_volume_index);
		struct light_volume_definition *definition = light_volume_definition_get(light_volume->definition_index);

		if (definition->count > 0 && definition->frames.count > 0)
		{
			struct light_volume_frame *frame = light_volume_interpolate_frames(definition, object_index);
			struct object_marker marker;
			real_vector3d eye_to_marker_vector;
			real brightness;
			real parallel_factor;
			boolean on_the_viewmodel; /* port: (light_volume_marker) */

			on_the_viewmodel = light_volume_marker(object_index, definition->attachment_marker, &marker);
			brightness = 1.f;
			vector_from_points3d(&render.camera.position, &marker.matrix.position, &eye_to_marker_vector);
			parallel_factor = ABS(dot_product3d(&render.camera.forward, &marker.matrix.forward));
			{
				real external_scale = 1.f;

				if (definition->far_fade_distance > 0.f)
				{
					brightness *= PIN(
						(dot_product3d(&render.camera.forward, &eye_to_marker_vector) - definition->far_fade_distance) /
						(definition->near_fade_distance - definition->far_fade_distance),
						0.f,
						1.f);
				}
				brightness *= PIN(
					(1.f - parallel_factor) * definition->perpendicular_brightness_scale +
					parallel_factor * definition->parallel_brightness_scale,
					0.f,
					1.f);
				if (object_get_function_value(object_index, definition->brightness_scale_source - 1, &external_scale))
					brightness *= external_scale;
			}

			if (
				brightness > 0.f &&
				(frame->color_hither.alpha > 0.f || frame->color_yon.alpha > 0.f) &&
				(frame->radius_hither > 0.f || frame->radius_yon > 0.f))
			{
				short count;
				short sprite_index;
				/* port: a volume on the viewmodel is drawn twice: on the
				gun, where the gun's depth hides it, and around the gun with
				no depth, so the world nearer than the viewmodel's projection
				does not. The flashlight beam still stops on a wall. */
				short pass;
				short pass_count;
				short stencil_mode = rasterizer_get_stencil_mode();
				boolean on_the_gun = on_the_viewmodel &&
					first_person_weapon_get_local_index(object_index) == render.local_player_index &&
					csstrcmp(definition->attachment_marker, "flashlight") != 0;

				/* port: only a plasma projectile lends its sprite to the surrounding glow. */
				boolean plasma_bloom = projectile_light_volume_has_bloom(object_index);

				pass_count = on_the_gun ? 2 : 1;
				for (pass = 0; pass < pass_count; pass++)
				{
				if (on_the_gun)
				{
					rasterizer_set_stencil_mode(pass == 0 ?
						RASTERIZER_STENCIL_MODE_ACCEPT :
						RASTERIZER_STENCIL_MODE_REJECT);
				}
				rasterizer_widget_begin(
					_widget_type_internal_sprite,
					!on_the_gun || pass == 0 ?
						FLAG(_rasterizer_widget_z_enable_bit) : 0);
				rasterizer_widget_set_texture(
					0,
					definition->map.index,
					definition->sequence_index);
				rasterizer_widget_batch_sprites(TRUE); /* port: one draw */
				count = definition->count;
				for (sprite_index = 0; sprite_index < count; sprite_index++)
				{
					real offset_fraction = pow1((real)sprite_index / (real)(count - 1), frame->offset_exponent);
					real_point3d position;
					real radius_fraction = pow1(offset_fraction, frame->radius_exponent);
					real radius = (1.f - radius_fraction) * frame->radius_hither + frame->radius_yon * radius_fraction;
					real color_fraction = pow1(offset_fraction, frame->color_exponent);
					real brightness_fraction = pow1(offset_fraction, frame->brightness_exponent);
					real_argb_color color;

					point_from_line3d(
						&marker.matrix.position,
						&marker.matrix.forward,
						offset_fraction * frame->length + frame->offset_from_marker,
						&position);
					rgb_colors_interpolate(
						&color.rgb,
						definition->flags &
							(FLAG(_light_volume_color_interpolate_in_hsv_bit) |
							 FLAG(_light_volume_color_interpolate_along_farthest_hue_path_bit)),
						&frame->color_hither.rgb,
						&frame->color_yon.rgb,
						color_fraction);
					color.alpha =
						(1.f - brightness_fraction) * frame->color_hither.alpha +
						frame->color_yon.alpha * brightness_fraction;
					color.alpha *= brightness;
					/* port: a wider, fainter copy uses the marker, fade and depth
					test of the bolt. The original sprite supplies its bright core. */
					if (plasma_bloom)
					{
						real_argb_color fringe = color;

						fringe.alpha *= 0.24f;
						rasterizer_widget_draw_sprite3d(&position, radius * 2.6f, NULL,
							0.0f, real_argb_color_to_pixel32(&fringe));
					}
					rasterizer_widget_draw_sprite3d(
						&position,
						radius,
						NULL,
						0.0f,
						real_argb_color_to_pixel32(&color));
				}
				rasterizer_widget_batch_sprites(FALSE); /* port: (drawn) */
				rasterizer_widget_end();
				}
				if (on_the_gun)
					rasterizer_set_stencil_mode(stencil_mode);
			}
		}
	}

	return;
}

void light_volume_submit(
	long object_index,
	long light_volume_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation)
{
	struct light_volume_datum *light_volume;
	struct light_volume_definition *definition;

	(void)lighting;
	if (object_index != NONE && light_volume_index != NONE)
	{
		light_volume = light_volume_get(light_volume_index);
		definition = light_volume_definition_get(light_volume->definition_index);
		if (definition->count > 0 && definition->frames.count > 0)
		{
			short source = definition->brightness_scale_source;
			/* port: a source past a to d is none (a map's; it read past the
			object's four values) */
			if (!(source >= _object_function_reference_a && source <= _object_function_reference_d))
			{
				source = 0;
			}
			if (!source || !animation || animation->values[source - 1] > 0.f)
			{
				struct object_marker marker;
				real_point3d delta;
				real distance;

				/* port: where it is drawn (light_volume_render) */
				light_volume_marker(object_index, definition->attachment_marker, &marker);
				delta.x = marker.matrix.position.x - render.camera.position.x;
				delta.y = marker.matrix.position.y - render.camera.position.y;
				delta.z = marker.matrix.position.z - render.camera.position.z;
				distance =
					render.camera.forward.i * delta.x +
					(render.camera.forward.j * delta.y +
					render.camera.forward.k * delta.z);

				if (definition->far_fade_distance == 0.f || distance < definition->far_fade_distance)
					rasterizer_widget_submit(
						object_index,
						light_volume_index,
						&marker.matrix.position,
						light_volume_render);
			}
		}
	}

	return;
}
