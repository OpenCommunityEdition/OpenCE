/*
FLAG_TEAM_TEXTURES.C

A CTF flag drawn with its team's picture of its textures.

Both teams' flags are one weapon tag (the globals' multiplayer flag), made
into an object for each team, whose owner team ctf says
(game_engine_ctf.c, create_the_flag); its cloth is drawn with the red or
blue shader by it (flags.c). A model's shaders draw the bitmap of each of
their maps that the model's shader permutation chooses, the permutation
modulo the bitmaps the map has (rasterizer_set_texture), and an object can
force the permutation its model draws with (render_model's
forced_shader_permutation_index; 0 is none).

So a flag whose model has a base map of three bitmaps or more, the
default, the red team's and the blue team's (a mod's: mods.c), is drawn
with permutation 1 for the red team and 2 for the blue, in a team game.
Every other map of the model has its bitmap chosen by the same permutation:
one of a single bitmap draws it, as before. A flag whose model has no such
base map, as every map's own has not, draws as it did, and a build without
this draws the default. Each machine draws by the team the flag is of on
it, which every machine of a network game knows (its cloth is drawn by
it); nothing is sent. The permutation travels with the model's parts to
those drawn later (transparent and camouflaged ones).
*/

/* ---------- headers */

#include "cseries.h"
#include "bitmaps/bitmap_group.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "items/weapons.h"
#include "models/model_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "shaders/shader_definitions.h"
#include "flag_team_textures.h"

#include <stddef.h>

/* ---------- constants */

enum
{
	/* shaders.c */
	_shader_type_model = 4,

	/* the bitmaps of a base map with a picture for each team: the default,
	the red team's, the blue team's */
	FLAG_TEAM_BITMAP_COUNT = 3,
	NUMBER_OF_FLAG_TEAMS = 2
};

/* ---------- structures */

/* a model's shader (models.c's model_shader_reference) */
struct flag_model_shader_reference
{
	struct tag_reference shader;
	short permutation_index;
	word pad;
	long unused[3];
};

/* a model shader, to its base map (rasterizer_xbox_models.c's
shader_model_definition, custom_edition_bitmaps.c's shader_model_maps) */
struct flag_shader_model
{
	struct shader shader;
	byte reserved28[0x7C];
	struct tag_reference base_map;
};

typedef char verify_flag_model_shader_reference_size[
	sizeof(struct flag_model_shader_reference) == 0x20 ? 1 : -1];
typedef char verify_flag_shader_model_base_map_index_offset[
	offsetof(struct flag_shader_model, base_map.index) == 0xB0 ? 1 : -1];

/* ---------- private code */

/* whether a model shader of the model `model_index` has a base map of a
picture for each team */
static boolean model_has_team_pictures(
	long model_index)
{
	struct model *model = model_index != NONE ? model_definition_get(model_index) : NULL;
	long shader_index;

	for (shader_index = 0; model && shader_index < model->shaders.count; shader_index++)
	{
		struct flag_model_shader_reference const *reference = TAG_BLOCK_GET_ELEMENT(
			&model->shaders,
			shader_index,
			struct flag_model_shader_reference);
		struct flag_shader_model const *shader;

		if (reference->shader.index == NONE)
			continue;
		shader = (struct flag_shader_model const *)shader_definition_get(reference->shader.index);
		if (shader->shader.base.type == _shader_type_model && shader->base_map.index != NONE &&
			bitmap_group_get(shader->base_map.index)->bitmaps.count >= FLAG_TEAM_BITMAP_COUNT)
		{
			return TRUE;
		}
	}

	return FALSE;
}

/* ---------- public code */

short flag_team_shader_permutation(
	long object_index,
	long model_index,
	short permutation)
{
	struct object_datum *object;
	short team_index;

	/* (a model drawn for no object passes NONE or 0, an index with no
	identifier) */
	if (permutation != 0 || object_index == NONE || !DATUM_INDEX_TO_IDENTIFIER(object_index) ||
		!game_engine_has_teams())
	{
		return permutation;
	}
	object = (struct object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_weapon);
	if (!object || !weapon_is_flag(object_index))
	{
		return permutation;
	}
	team_index = object->object.owner_team_index;
	if (!VALID_INDEX(team_index, NUMBER_OF_FLAG_TEAMS) || !model_has_team_pictures(model_index))
	{
		return permutation;
	}

	/* (_team_red 0, _team_blue 1: after the default) */
	return (short)(team_index + 1);
}
