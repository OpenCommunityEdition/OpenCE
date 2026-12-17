/*
GAME_ENGINE_KING.C

symbols in this file:
000A0030 0010:
	_king_engine_dispose (0000)
000A0040 0020:
	_point3d_to_point2d (0000)
000A0060 0350:
	_find_hill (0000)
000A03B0 0010:
	_king_engine_dispose_from_old_map (0000)
000A03C0 0020:
	_king_engine_player_added (0000)
000A03E0 0010:
	_king_engine_game_ending (0000)
000A03F0 0020:
	_king_engine_game_starting (0000)
000A0410 0010:
	_king_engine_statistics_append (0000)
000A0420 0010:
	_king_engine_handle_client_message (0000)
000A0430 0010:
	_king_engine_handle_server_message (0000)
000A0440 0010:
	_king_engine_pregame_post_rasterize (0000)
000A0450 0090:
	_player_inside_hill (0000)
000A04E0 0160:
	_king_engine_player_update (0000)
000A0640 01c0:
	_king_calculate_hill_state (0000)
000A0800 0010:
	_king_engine_player_damaged_player (0000)
000A0810 0010:
	_king_engine_player_killed_player (0000)
000A0820 0190:
	_king_engine_display_score (0000)
000A09B0 0010:
	_king_engine_prespawn_player_update (0000)
000A09C0 0040:
	_king_get_score (0000)
000A0A00 0090:
	_render_dynamic_quad_initialize (0000)
000A0A90 02b0:
	_render_dynamic_quad (0000)
000A0D40 0040:
	_king_get_score_string (0000)
000A0D80 0060:
	_king_get_score_header_string (0000)
000A0DE0 0030:
	_king_get_team_score_string (0000)
000A0E10 0020:
	_king_engine_goal_matches_player (0000)
000A0E30 0070:
	_find_next_hill (0000)
000A0EA0 0110:
	_king_engine_initialize_for_new_map (0000)
000A0FB0 03a0:
	_king_engine_post_rasterize (0000)
000A1350 0110:
	_king_engine_update (0000)
0025BDC0 000d:
	??_C@_0N@DGPCNCJC@NULL?5?$CB?$DN?5flag?$AA@ (0000)
0025BDD0 0027:
	??_C@_0CH@IHPMMFJJ@c?3?2halo?2SOURCE?2game?2game_engine_@ (0000)
0025BDF8 0023:
	??_C@_0CD@DHKICDEA@king_globals?4hill_point_count?5?$CB?$DN@ (0000)
0025BE1C 0014:
	??_C@_0BE@EEOONBNI@FAILED?5TO?5FIND?5HILL?$AA@ (0000)
0025BE30 000b:
	??_C@_0L@HEFOOJCG@crown_blue?$AA@ (0000)
0025BE3C 0038:
	??_C@_0DI@GPEOKAOO@failed?5to?5find?5hill?5?$CD?$CFd?5most?5lik@ (0000)
002DE488 0088:
	_king_engine (0000)
0043E948 0230:
	_king_globals (0000)
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "game/game_engine_king.h"
#include "game/game_engine_place.h"
#include "game/players.h"
#include "main/console.h"
#include "math/geometry.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_model_types.h"
#include "rasterizer/rasterizer_models.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "units/units.h"
#include "headhunter.h" /* port: port/linux/game/headhunter.c */

/* ---------- constants */

enum
{
	/* port: king_globals' score slots follow the session player limit */
	MAXIMUM_KING_SCORE_SLOTS = HALO_PORT_MAXIMUM_NETWORK_PLAYERS,
	MAXIMUM_HILL_POINTS = 12,
	MAXIMUM_HILLS = 64,
	NUMBER_OF_DEFAULT_ANIMATION_VALUES = 4,

	HILL_MOVE_TIME = TICKS_PER_MINUTE,
	HILL_CONTROL_TIME = 10*TICKS_PER_SECOND,
	HILL_SCORE_SOUND_INTERVAL = 5*TICKS_PER_SECOND,
	HILL_30_SECOND_WARNING = 30*TICKS_PER_SECOND,
	HILL_60_SECOND_WARNING = TICKS_PER_MINUTE,

	/* port: Multi-Hill's most hills at once (king_variant.multi_hill) */
	MAXIMUM_HILLS_AT_ONCE = 5,
};

enum
{
	_multiplayer_sound_60_seconds = 0x2,
	_multiplayer_sound_30_seconds,
	_multiplayer_sound_red_60_seconds,
	_multiplayer_sound_red_30_seconds,
	_multiplayer_sound_blue_60_seconds,
	_multiplayer_sound_blue_30_seconds,
	_multiplayer_sound_hill_move = 0x1E,
	_multiplayer_sound_team_king = 0x20,
	_multiplayer_sound_king = 0x24,
	_multiplayer_sound_hill_contested = 0x27,
	_multiplayer_sound_hill_controlled,
	_multiplayer_sound_countdown_timer_end = 0x2A,
};

enum
{
	_string_place_score_seconds = 0x9B,
	_string_ally_name_is_on_the_hill_score_seconds,
	_string_enemy_name_is_on_the_hill_score_seconds,
	_string_time,
};

/* ---------- macros */

/* ---------- structures */

typedef char verify_model_vertex_uncompressed_size[
	sizeof(struct model_vertex_uncompressed) == 0x44 ? 1 : -1];
typedef char verify_model_vertex_compressed_size[
	sizeof(struct model_vertex_compressed) == 0x20 ? 1 : -1];

typedef char verify_rasterizer_model_begin_parameters_size[
	sizeof(struct rasterizer_model_begin_parameters) == 0xCC ? 1 : -1];

/* January scenario flag layout consumed by the King map scan. */
typedef char verify_scenario_netgame_flag_size[
	sizeof(struct scenario_netgame_flag) == 0x94 ? 1 : -1];
typedef char verify_scenario_netgame_flags_offset[
	offsetof(struct scenario, netgame_flags) == 0x378 ? 1 : -1];

/* port: a hill in play (Multi-Hill has several at once): where it is, and
who holds it. The first is king_globals' own hill (king_hills_to_globals),
which a game of one hill plays as January did */
struct king_hill
{
	long hill_id;
	long hill_point_count;
	real_point3d hill_points[MAXIMUM_HILL_POINTS];
	real_point2d convex_hull[MAXIMUM_HILL_POINTS];
	real_point3d hill_center;
	real hill_top;
	real hill_bottom;
	long hill_state;
	long hill_controlled_count;
	long hill_previous_controller;
};

/* port: the hills after the first that the host sends its clients after
king_globals (game_engine_king_write_network_state), with Multi-Hill on
only: a game of one hill sends what January's layout holds */
struct king_extra_hills_network_state
{
	long hill_count;
	long hill_ids[MAXIMUM_HILLS_AT_ONCE - 1];
};

/* ---------- prototypes */

static void point3d_to_point2d(
	real_point3d const *points,
	real_point2d *points2d,
	long point_count);
static void find_hill(
	struct king_hill *hill);
static long find_next_hill(
	long hill_id);
static boolean player_inside_hill(
	long player_index);
static boolean player_inside_this_hill(
	long player_index,
	struct king_hill const *hill);
static void king_calculate_hill_state(
	struct king_hill *hill);
static void king_render_hill(
	struct king_hill const *hill);
static long king_hills_wanted(
	void);
static void king_pick_extra_hills(
	boolean moving);
static boolean king_hills_changed(
	long const *previous_ids,
	short previous_count);
static void king_hills_to_globals(
	void);

/* ---------- globals */

/* Shared rasterizer defaults, named by the January image. */
real_rgb_color global_default_animation_colors[4];
real global_default_animation_values[4];

static struct king_globals king_globals = { 0 };
/* king_engine_num_hills: name from the 2003 PC demo PDB (file static short at king_globals+0x1AC),
 * corroborated by January: same .bss contribution offset, width and neighbours */
static short king_engine_num_hills = 0;
static short king_engine_hills[MAXIMUM_HILLS] = { 0 };
/* port: the hills in play (the first king_globals' own), and how many */
static struct king_hill king_hills[MAXIMUM_HILLS_AT_ONCE] = { 0 };
static short king_hill_count = 0;

/* network_game_globals.c's */
boolean network_game_distributed_client(void);

/* ---------- public code */

static void king_engine_dispose(
	void)
{
	return;
}

static void king_engine_dispose_from_old_map(
	void)
{
	return;
}

static void king_engine_game_ending(
	void)
{
	return;
}

static void king_engine_statistics_append(
	long statistic)
{
	return;
}

static void king_engine_handle_client_message(
	void *message)
{
	return;
}

static void king_engine_handle_server_message(
	void *message)
{
	return;
}

static void king_engine_pregame_post_rasterize(
	void)
{
	return;
}

static void king_engine_post_rasterize(
	void)
{
	short hill_index;

	/* port: each hill in play (Multi-Hill's several) */
	for (hill_index = 0; hill_index < king_hill_count; hill_index++)
		king_render_hill(&king_hills[hill_index]);

	return;
}

static void king_render_hill(
	struct king_hill const *hill)
{
	struct game_globals *game_globals;
	struct game_globals_multiplayer_information *multiplayer_information;
	long hill_point_count;
	long shader_index;
	long point_index;
	real hill_perimeter;
	real accumulated_distance;
	real inverse_segment_count;
	real texels_per_unit;
	real previous_u;

	global_scenario_get();
	game_globals = scenario_get_game_globals();
	multiplayer_information = TAG_BLOCK_GET_ELEMENT(
		&game_globals->multiplayer_information,
		0,
		struct game_globals_multiplayer_information);
	hill_perimeter = 0.0f;
	shader_index = multiplayer_information->hill_shader.index;
	hill_point_count = hill->hill_point_count;

	for (point_index = 0; point_index < hill->hill_point_count; point_index++)
	{
		hill_perimeter += distance3d(
			&hill->hill_points[point_index],
			&hill->hill_points[
				point_index + 1 == hill->hill_point_count ? 0 : point_index + 1]);
	}

	inverse_segment_count = (real)(1.0/floor(hill_perimeter + 0.5f));
	texels_per_unit = 1.0f/(inverse_segment_count*hill_perimeter);
	previous_u = 0.0f;
	accumulated_distance = 0.0f;

	for (point_index = 0; point_index < hill_point_count; point_index++)
	{
		struct model_vertex_uncompressed vertices[NUMBER_OF_VERTICES_PER_QUADRILATERAL];
		real_vector3d sides[2];
		real_vector3d normal;
		real edge_length = distance3d(
			&hill->hill_points[point_index],
			&hill->hill_points[
				point_index + 1 == hill_point_count ? 0 : point_index + 1]);
		real edge_end_u = (edge_length + accumulated_distance)*texels_per_unit;

		accumulated_distance = edge_length + accumulated_distance;
		csmemset(vertices, 0, sizeof(vertices));
		vertices[1].position = hill->hill_points[point_index];
		vertices[1].position.z += 0.8f;
		vertices[0].position = hill->hill_points[point_index];
		vertices[2].position = vertices[3].position = hill->hill_points[
			point_index + 1 == hill_point_count ? 0 : point_index + 1];
		vertices[2].position.z += 0.8f;

		vector_from_points3d(&vertices[0].position, &vertices[1].position, &sides[0]);
		vector_from_points3d(&vertices[1].position, &vertices[2].position, &sides[1]);
		cross_product3d(&sides[0], &sides[1], &normal);
		normalize3d(&normal);
		vertices[0].normal = vertices[1].normal = vertices[2].normal = vertices[3].normal = normal;

		vertices[0].texcoord.x = previous_u*inverse_segment_count;
		vertices[0].texcoord.y = 1.0f;
		vertices[1].texcoord.x = previous_u*inverse_segment_count;
		vertices[1].texcoord.y = 0.2f;
		vertices[2].texcoord.x = edge_end_u*inverse_segment_count;
		vertices[2].texcoord.y = 0.2f;
		vertices[3].texcoord.x = edge_end_u*inverse_segment_count;
		vertices[3].texcoord.y = 1.0f;
		previous_u = edge_end_u;

		render_dynamic_quad(
			vertices,
			shader_index,
			NULL,
			NULL,
			1.0f/inverse_segment_count,
			1.0f);
	}

	return;
}

static void king_engine_player_damaged_player(
	long damaging_player_index,
	long dead_player_index,
	boolean damage_type)
{
	return;
}

static void king_engine_player_killed_player(
	long killing_player_index,
	long killing_object_index,
	long dead_player_index,
	boolean friendly_fire)
{
	return;
}

static void king_engine_prespawn_player_update(
	long player_index)
{
	return;
}

static void king_engine_player_added(
	long player_index)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	/* port: not the time of a player who quit from the slot (as slayer's) */
	king_globals.on_the_hill[slot] = FALSE;
	if (!game_engine_has_teams())
	{
		king_globals.score[slot] = 0;
		king_globals.score_tick[slot] = 0;
	}

	return;
}

static void king_engine_game_starting(
	void)
{
	game_engine_play_multiplayer_sound(
		game_engine_has_teams() ?
			_multiplayer_sound_team_king :
			_multiplayer_sound_king);

	return;
}

static wchar_t *king_get_score_string(
	long player_index,
	wchar_t *buffer)
{
	struct player_datum *player = player_get(player_index);

	ticks_to_unicode_time_string(
		player->statistics.multiplayer_statistics.king_statistics.time_on_hill,
		256,
		buffer);

	return buffer;
}

static wchar_t *king_get_team_score_string(
	long team_index,
	wchar_t *buffer)
{
	ticks_to_unicode_time_string(
		king_globals.score[team_index],
		256,
		buffer);

	return buffer;
}

static boolean king_engine_initialize_for_new_map(
	void)
{
	struct scenario *scenario = global_scenario_get();
	/* port: a long counter, for a map's long count */
	long flag_index;

	csmemset(&king_globals, 0, sizeof(king_globals));
	king_engine_num_hills = 0;
	for (flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(
			&scenario->netgame_flags,
			flag_index,
			struct scenario_netgame_flag);

		if (flag->type == _netgame_flag_hill)
		{
			boolean found = FALSE;
			short hill_index;

			for (hill_index = 0; hill_index < king_engine_num_hills; hill_index++)
			{
				if (king_engine_hills[hill_index] == flag->team_index)
				{
					found = TRUE;
					break;
				}
			}
			/* port: no more hills than king_engine_hills holds (a map's
			flags; released maps have at most 14 hills) */
			if (!found && king_engine_num_hills >= MAXIMUM_HILLS)
			{
				error(_error_silent, "### ERROR more than %d king of the hill hills; the rest are ignored", MAXIMUM_HILLS);
				break;
			}
			if (!found)
				king_engine_hills[king_engine_num_hills++] = flag->team_index;
		}
	}

	csmemset(king_hills, 0, sizeof(king_hills));
	king_hills[0].hill_id = 0;
	king_globals.hill_timer = HILL_MOVE_TIME;
	king_hills[0].hill_previous_controller = NONE;
	king_hills[0].hill_state = king_hill_uncontrolled;
	find_hill(&king_hills[0]);
	king_hill_count = 1;
	/* port: Multi-Hill's other hills (the host's, on its clients:
	game_engine_king_read_network_state) */
	king_pick_extra_hills(FALSE);
	king_hills_to_globals();
	match_assert(
		"c:\\halo\\SOURCE\\game\\game_engine_king.c",
		0x154,
		king_globals.hill_point_count != 0);

	render_dynamic_quad_initialize();

	return TRUE;
}

static void king_engine_player_update(
	long player_index)
{
	struct player_datum *player = player_get(player_index);

	game_engine_state_message(player_index, NONE, NONE);
	king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] = FALSE;
	if (player->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(player->unit_index);

		if (game_engine_can_score() && player_inside_hill(player_index))
		{
			king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] = TRUE;
			/* (a client of the distributed netcode has the host's scores,
			game_engine_king_read_network_state, and shows who is on the
			hill as it sees them) */
			/* port: (and Headhunter scores the skulls brought to the hill,
			not the time on it: game_engine_king_add_score) */
			if (!network_game_distributed_client() && !headhunter_enabled())
				player->statistics.multiplayer_statistics.king_statistics.time_on_hill++;
			if (!network_game_distributed_client() && !headhunter_enabled() &&
				king_globals.score_tick[player->team_index] < game_time_get())
			{
				long score_to_win;
				long score;

				king_globals.score[player->team_index]++;
				king_globals.score_tick[player->team_index] = game_time_get();
				score_to_win = game_engine_get_variant()->universal_variant.score_to_win*TICKS_PER_MINUTE;
				score = king_globals.score[player->team_index];
				if (score_to_win - score == HILL_30_SECOND_WARNING)
				{
					if (game_engine_has_teams())
					{
						game_engine_play_multiplayer_sound(
							player->team_index ?
								_multiplayer_sound_blue_30_seconds :
								_multiplayer_sound_red_30_seconds);
					}
					else
					{
						game_engine_play_multiplayer_sound(_multiplayer_sound_30_seconds);
					}
				}
				if (score_to_win - score == HILL_60_SECOND_WARNING)
				{
					if (game_engine_has_teams())
					{
						game_engine_play_multiplayer_sound(
							player->team_index ?
								_multiplayer_sound_blue_60_seconds :
								_multiplayer_sound_red_60_seconds);
					}
					else
					{
						game_engine_play_multiplayer_sound(_multiplayer_sound_60_seconds);
					}
				}
				if (king_globals.score[player->team_index] > 0 &&
					king_globals.score[player->team_index] % HILL_SCORE_SOUND_INTERVAL == 0 &&
					king_globals.score[player->team_index] < score_to_win)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer_end);
				}
				if (score >= score_to_win)
					game_engine_end_game();
			}
			game_engine_state_message(player_index, king_message_you_are_on_the_hill, player_index);
		}
	}

	return;
}

static boolean king_engine_display_score(
	long player_index,
	long message,
	long message_player_index,
	wchar_t *buffer,
	long buffer_size)
{
	struct player_datum *player = player_get(player_index);
	boolean result = TRUE;
	long string_list_index;
	wchar_t *string;

	switch (message)
	{
	case king_message_enemy_on_the_hill:
	case king_message_ally_on_the_hill:
	case king_message_you_are_on_the_hill:
		{
			struct player_datum *other_player = player_get(message_player_index);
			long score = king_globals.score[other_player->team_index]/TICKS_PER_SECOND;

			if (message == king_message_you_are_on_the_hill)
			{
				wchar_t *place_name = get_place_name(
					game_engine_get_place(player_index, _get_score_team));

				string_list_index = tag_loaded('ustr', "ui\\multiplayer_game_text");
				if (string_list_index != NONE)
				{
					string = unicode_string_list_get_string(
						string_list_index,
						_string_place_score_seconds);
				}
				else
					string = L"";
				usnprintf(buffer, buffer_size, ustring_format_checked(string, "sd"), place_name, score);
			}
			else if (message == king_message_ally_on_the_hill)
			{
				string_list_index = tag_loaded('ustr', "ui\\multiplayer_game_text");
				if (string_list_index != NONE)
				{
					string = unicode_string_list_get_string(
						string_list_index,
						_string_ally_name_is_on_the_hill_score_seconds);
				}
				else
					string = L"";
				usnprintf(buffer, buffer_size, ustring_format_checked(string, "sd"), other_player->name, score);
			}
			else if (message == king_message_enemy_on_the_hill)
			{
				string_list_index = tag_loaded('ustr', "ui\\multiplayer_game_text");
				if (string_list_index != NONE)
				{
					string = unicode_string_list_get_string(
						string_list_index,
						_string_enemy_name_is_on_the_hill_score_seconds);
				}
				else
					string = L"";
				usnprintf(buffer, buffer_size, ustring_format_checked(string, "sd"), other_player->name, score);
			}
			else
			{
				match_assert(
					"c:\\halo\\SOURCE\\game\\game_engine_king.c",
					0x3A2,
					!"unreachable");
			}
		}
		break;

	default:
		result = FALSE;
		break;
	}

	return result;
}

/* port: the team keeps its score when its last player leaves. */
long king_get_team_score(long team_index)
{
	return king_globals.score[team_index];
}

/* port: whether a player is on a hill in play, as king_engine_player_update
found them this tick (Headhunter's deliveries: headhunter.c) */
boolean game_engine_king_player_on_hill(
	long player_index)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	return VALID_INDEX(slot, MAXIMUM_KING_SCORE_SLOTS) && king_globals.on_the_hill[slot];
}

/* port: (the host) score added to a player's team's (their own in a free
for all), which its clients take with king_globals, and to their time on
the hill, which is their own score; the team's score after */
long game_engine_king_add_score(
	long player_index,
	long score)
{
	struct player_datum *player = player_get(player_index);
	struct king_statistics *statistics = &player->statistics.multiplayer_statistics.king_statistics;

	if (!VALID_INDEX(player->team_index, MAXIMUM_KING_SCORE_SLOTS))
		return 0;
	king_globals.score[player->team_index] += score;
	king_globals.score_tick[player->team_index] = game_time_get();
	/* (a short) */
	statistics->time_on_hill = (short)MIN(statistics->time_on_hill + score, 0x7FFF);
	return king_globals.score[player->team_index];
}

static long king_get_score(
	long player_index,
	enum get_score_type score_type)
{
	struct player_datum *player = player_get(player_index);

	if (score_type == _get_score_individual)
		return player->statistics.multiplayer_statistics.king_statistics.time_on_hill;

	return king_get_team_score(player->team_index);
}

void render_dynamic_quad_initialize(
	void)
{
	short i;

	global_default_animation_colors[0] = *global_real_rgb_white;
	global_default_animation_colors[1] = *global_real_rgb_white;
	global_default_animation_colors[2] = *global_real_rgb_white;
	global_default_animation_colors[3] = *global_real_rgb_white;
	for (i = 0; i < NUMBER_OF_DEFAULT_ANIMATION_VALUES; i++)
		global_default_animation_values[i] = 0.0f;

	return;
}

void render_dynamic_quad(
	struct model_vertex_uncompressed *verts,
	long shader_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation,
	real u_scale,
	real v_scale)
{
	long triangle_buffer_index;
	long vertex_buffer_index;

	rasterizer_globals.current_lock_operation = _rasterizer_lock_koth;
	triangle_buffer_index = rasterizer_dynamic_triangles_new(2);
	vertex_buffer_index = rasterizer_dynamic_vertices_new(_rasterizer_vertex_type_model_compressed, 4);
	if (triangle_buffer_index != NONE && vertex_buffer_index != NONE)
	{
		void *vertices = rasterizer_dynamic_vertices_lock(vertex_buffer_index);
		short *triangles = rasterizer_dynamic_triangles_lock(triangle_buffer_index);
		struct rasterizer_model_begin_parameters parameters;
		real_point3d centroid;
		struct shader *shader;

		rasterizer_geometry_compress_vertices(
			_rasterizer_vertex_type_model_uncompressed,
			4,
			vertices,
			4*sizeof(struct model_vertex_compressed),
			verts,
			4*sizeof(struct model_vertex_uncompressed));
		triangles[0] = 0;
		triangles[1] = 1;
		triangles[2] = 2;
		triangles[3] = 2;
		triangles[4] = 3;
		triangles[5] = 0;
		rasterizer_dynamic_triangles_unlock(triangle_buffer_index);
		rasterizer_dynamic_vertices_unlock(vertex_buffer_index);

		shader = shader_definition_get(shader_index);
		centroid.x = (verts[0].position.x + verts[1].position.x + verts[2].position.x + verts[3].position.x)*0.25f;
		centroid.y = (verts[0].position.y + verts[1].position.y + verts[2].position.y + verts[3].position.y)*0.25f;
		centroid.z = (verts[0].position.z + verts[1].position.z + verts[2].position.z + verts[3].position.z)*0.25f;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.unique_identifier = 1;
		parameters.skinning.node_matrices = global_identity4x3;
		parameters.skinning.node_matrix_count = 1;
		if (lighting)
		{
			parameters.lighting = *lighting;
		}
		else
		{
			parameters.lighting.ambient_color = *global_real_rgb_white;
			parameters.lighting.distant_light_count = 0;
			parameters.lighting.point_light_count = 0;
			parameters.lighting.reflection_tint_color = *global_real_argb_white;
			parameters.lighting.shadow_vector.i = 0.0f;
			parameters.lighting.shadow_vector.j = 1.0f;
			parameters.lighting.shadow_vector.k = 0.0f;
			parameters.lighting.shadow_color = *global_real_rgb_black;
		}
		if (animation)
		{
			parameters.animation = *animation;
		}
		else
		{
			parameters.animation.colors = global_default_animation_colors;
			parameters.animation.values = global_default_animation_values;
		}
		parameters.centroid = centroid;
		parameters.base_map_scale.i = u_scale;
		parameters.base_map_scale.j = v_scale;

		rasterizer_profile_enable(FALSE);
		rasterizer_models_begin(FALSE);
		rasterizer_model_begin(&parameters, TRUE);
		if (shader_type_is_transparent(shader->base.type))
		{
			rasterizer_model_transparent_geometry_submit(
				shader,
				0,
				NULL,
				triangle_buffer_index,
				2,
				NULL,
				vertex_buffer_index,
				&centroid,
				NULL);
		}
		else
		{
			rasterizer_model_draw(
				shader,
				0,
				NULL,
				triangle_buffer_index,
				2,
				NULL,
				vertex_buffer_index);
		}
		rasterizer_model_end();
		rasterizer_models_end();
		rasterizer_profile_enable(TRUE);
		rasterizer_dynamic_triangles_delete(triangle_buffer_index);
		rasterizer_dynamic_vertices_delete(vertex_buffer_index);
	}
	rasterizer_globals.current_lock_operation = _rasterizer_lock_none;

	return;
}

static wchar_t *king_get_score_header_string(
	wchar_t *buffer)
{
	long string_list_index = tag_loaded('ustr', "ui\\multiplayer_game_text");
	wchar_t const *string;

	if (string_list_index != NONE)
	{
		string = unicode_string_list_get_string(
			string_list_index,
			_string_time);
	}
	else
	{
		string = L"";
	}
	/* port: bounded (a map's text, into its callers' score_string[256]) */
	ustrncpy_terminated(buffer, string, 256);

	return buffer;
}

static boolean king_engine_goal_matches_player(
	long player_index,
	long goal_index)
{
	boolean matches = !king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];

	return matches;
}

static void king_engine_update(
	void)
{
	short hill_tries;

	/* (a client of the distributed netcode has the host's hill) */
	if (!network_game_distributed_client() &&
		game_engine_can_score() &&
		game_engine_get_variant()->game_engine_variant.king.moving_hill &&
		--king_globals.hill_timer == 0)
	{
		/* port: the hills in play before they move (king_hills_changed) */
		long previous_ids[MAXIMUM_HILLS_AT_ONCE];
		short previous_count = king_hill_count;
		short previous_index;

		for (previous_index = 0; previous_index < previous_count; previous_index++)
			previous_ids[previous_index] = king_hills[previous_index].hill_id;
		king_globals.hill_timer = HILL_MOVE_TIME;
		king_hills[0].hill_id = find_next_hill(king_hills[0].hill_id);
		find_hill(&king_hills[0]);
		game_engine_play_multiplayer_sound(_multiplayer_sound_hill_move);
		/* port: and no more tries than there are hills: a map whose hills
		have no area (two flags, or flags in a line) has none to find, and
		the next hill of one hill is itself */
		hill_tries = 0;
		while (king_hills[0].hill_point_count == 0)
		{
			error(2, "failed to find hill #%d most likely bad point placement", king_hills[0].hill_id);
			if (king_hills[0].hill_id == 0 || ++hill_tries >= MAXIMUM_HILLS)
				break;

			king_hills[0].hill_id = find_next_hill(king_hills[0].hill_id);
			find_hill(&king_hills[0]);
			game_engine_play_multiplayer_sound(_multiplayer_sound_hill_move);
		}
		/* port: and Multi-Hill's others move with it */
		king_pick_extra_hills(TRUE);
		/* port: and Headhunter's chat says so, when they went elsewhere
		(port/linux/game/headhunter.c) */
		if (king_hills_changed(previous_ids, previous_count))
			headhunter_hills_moved();
	}

	if (king_hills[0].hill_point_count > 0)
	{
		real_point3d position = king_hills[0].hill_center;

		/* port: Headhunter's hills show the skull (headhunter_hill_nav_point) */
		game_engine_set_goal_position(0, &position, 0.0f, headhunter_hill_nav_point(), NONE, NONE, NONE);
	}
	else
	{
		console_printf(FALSE, "FAILED TO FIND HILL");
	}
	/* port: Multi-Hill's other hills' markers (goals 1 on), and none for
	the slots of hills no longer in play */
	{
		short hill_index;

		for (hill_index = 1; hill_index < MAXIMUM_HILLS_AT_ONCE; hill_index++)
		{
			if (hill_index < king_hill_count && king_hills[hill_index].hill_point_count > 0)
			{
				real_point3d position = king_hills[hill_index].hill_center;

				game_engine_set_goal_position(hill_index, &position, 0.0f, headhunter_hill_nav_point(), NONE, NONE,
					NONE);
			}
			else if (game_engine_get_goal_in_use(hill_index))
			{
				game_engine_clear_goal_position(hill_index);
			}
		}
		for (hill_index = 0; hill_index < king_hill_count; hill_index++)
			king_calculate_hill_state(&king_hills[hill_index]);
	}
	king_hills_to_globals();

	return;
}


/* ---------- private code */

static void point3d_to_point2d(
	real_point3d const *points,
	real_point2d *points2d,
	long point_count)
{
	long i;

	for (i = 0; i < point_count; i++)
	{
		points2d[i].x = points[i].x;
		points2d[i].y = points[i].y;
	}

	return;
}

static void find_hill(
	struct king_hill *hill)
{
	struct scenario *scenario = global_scenario_get();
	long flag_indices[MAXIMUM_HILL_POINTS];
	real_point3d points[MAXIMUM_HILL_POINTS];
	real_point2d points2d[MAXIMUM_HILL_POINTS];
	short hull_indices[MAXIMUM_HILL_POINTS];
	real_point3d minimum, maximum;
	long point_count;
	short hull_point_count;
	long i;

	point_count = find_netgame_flags(
		NULL,
		0.0f,
		0.0f,
		_netgame_flag_hill,
		(short)hill->hill_id,
		MAXIMUM_HILL_POINTS,
		flag_indices);
	hill->hill_point_count = point_count;
	if (point_count)
	{
		for (i = 0; i < point_count; i++)
		{
			struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(
				&scenario->netgame_flags,
				flag_indices[i],
				struct scenario_netgame_flag);

			match_assert(
				"c:\\halo\\SOURCE\\game\\game_engine_king.c",
				0xDE,
				NULL != flag);
			points[i] = flag->position;
		}
		if (point_count == 1)
		{
			points[1] = points[0];
			points[2] = points[0];
			points[3] = points[0];
			points[0].x -= 1.0f;
			points[0].y -= 1.0f;
			points[1].x += 1.0f;
			points[1].y -= 1.0f;
			points[2].x -= 1.0f;
			points[2].y += 1.0f;
			points[3].x += 1.0f;
			points[3].y += 1.0f;
			point_count = 4;
		}
		point3d_to_point2d(points, points2d, point_count);
		hull_point_count = convex_hull2d(point_count, points2d, hull_indices);
		for (i = 0; i < hull_point_count; i++)
		{
			hill->hill_points[i] = points[hull_indices[i]];
			hill->convex_hull[i] = points2d[hull_indices[i]];
		}
		hill->hill_point_count = hull_point_count;

		minimum = hill->hill_points[0];
		maximum = hill->hill_points[0];
		for (i = 0; i < hull_point_count; i++)
		{
			minimum.x = MIN(minimum.x, hill->hill_points[i].x);
			minimum.y = MIN(minimum.y, hill->hill_points[i].y);
			minimum.z = MIN(minimum.z, hill->hill_points[i].z);
			maximum.x = MAX(maximum.x, hill->hill_points[i].x);
			maximum.y = MAX(maximum.y, hill->hill_points[i].y);
			maximum.z = MAX(maximum.z, hill->hill_points[i].z);
		}
		hill->hill_bottom = minimum.z - 0.1f;
		hill->hill_top = maximum.z + 0.8f;
		hill->hill_center.x = (maximum.x + minimum.x)*0.5f;
		hill->hill_center.y = (maximum.y + minimum.y)*0.5f;
		hill->hill_center.z = (maximum.z + minimum.z)*0.5f;
	}

	return;
}

/* port: on any hill in play (Multi-Hill's several) */
static boolean player_inside_hill(
	long player_index)
{
	short hill_index;

	for (hill_index = 0; hill_index < king_hill_count; hill_index++)
	{
		if (player_inside_this_hill(player_index, &king_hills[hill_index]))
			return TRUE;
	}

	return FALSE;
}

static boolean player_inside_this_hill(
	long player_index,
	struct king_hill const *hill)
{
	boolean inside = FALSE;

	if (player_index != NONE && hill->hill_point_count > 0)
	{
		struct player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(player->unit_index);
			real_point3d const *position = &unit->object.bounding_sphere_center;

			if (position->z >= hill->hill_bottom && position->z <= hill->hill_top)
			{
				real_point2d point;

				point.x = position->x;
				point.y = position->y;
				inside = convex_hull2d_test_point(
					hill->hill_point_count,
					hill->convex_hull,
					&point,
					0.0f);
			}
		}
	}

	return inside;
}

/* (port: a hill's, of the players on it: those on the hills, on this one) */
static void king_calculate_hill_state(
	struct king_hill *hill)
{
	struct player_datum *player;

	if (game_engine_has_teams())
	{
		struct data_iterator player_iterator;
		long red_count = 0;
		long blue_count = 0;

		data_iterator_new(&player_iterator, player_data);
		player = (struct player_datum *)data_iterator_next(&player_iterator);
		while (player)
		{
			if (king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.datum_index)] &&
				(king_hill_count == 1 || player_inside_this_hill(player_iterator.datum_index, hill)))
			{
				if (player->team_index)
					blue_count++;
				else
					red_count++;
			}
			player = (struct player_datum *)data_iterator_next(&player_iterator);
		}

		if (blue_count)
		{
			if (red_count)
			{
				hill->hill_state = king_hill_contested;
				/* port: (none of the announcer's hill lines in Headhunter, where
				the hill takes skulls and its time scores nothing) */
				if (hill->hill_controlled_count > HILL_CONTROL_TIME && !headhunter_enabled())
					game_engine_play_multiplayer_sound(_multiplayer_sound_hill_contested);
				hill->hill_controlled_count = 0;
			}
			else
			{
				if (hill->hill_state == king_hill_controlled_blue)
					hill->hill_controlled_count++;
				else
					hill->hill_controlled_count = 0;
				hill->hill_state = king_hill_controlled_blue;
			}
		}
		else if (!red_count)
		{
			hill->hill_state = king_hill_uncontrolled;
			hill->hill_controlled_count = 0;
		}
		else
		{
			if (hill->hill_state == king_hill_controlled_red)
				hill->hill_controlled_count++;
			else
				hill->hill_controlled_count = 0;
			hill->hill_state = king_hill_controlled_red;
		}
	}
	else
	{
		struct data_iterator player_iterator;
		long player_count = 0;
		long controller;

		data_iterator_new(&player_iterator, player_data);
		player = (struct player_datum *)data_iterator_next(&player_iterator);
		while (player)
		{
			if (king_globals.on_the_hill[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.datum_index)] &&
				(king_hill_count == 1 || player_inside_this_hill(player_iterator.datum_index, hill)))
			{
				controller = player_iterator.datum_index;
				player_count++;
			}
			player = (struct player_datum *)data_iterator_next(&player_iterator);
		}

		if (player_count > 1)
		{
			hill->hill_state = king_hill_contested;
			/* port: (nor here) */
			if (hill->hill_controlled_count > HILL_CONTROL_TIME && !headhunter_enabled())
				game_engine_play_multiplayer_sound(_multiplayer_sound_hill_contested);
			hill->hill_controlled_count = 0;
			hill->hill_previous_controller = NONE;
		}
		else if (player_count)
		{
			if (hill->hill_state == king_hill_controlled &&
				controller == hill->hill_previous_controller)
			{
				hill->hill_controlled_count++;
			}
			else
			{
				hill->hill_controlled_count = 0;
				hill->hill_previous_controller = controller;
			}
			hill->hill_state = king_hill_controlled;
		}
		else
		{
			hill->hill_previous_controller = NONE;
			hill->hill_state = king_hill_uncontrolled;
			hill->hill_controlled_count = 0;
		}
	}

	/* port: (nor "hill controlled") */
	if (hill->hill_controlled_count == HILL_CONTROL_TIME && !headhunter_enabled())
		game_engine_play_multiplayer_sound(_multiplayer_sound_hill_controlled);

	return;
}

static long find_next_hill(
	long hill_id)
{
	/* port: with no other hill (a map with one), the same hill. January left
	it unset, and king_engine_update could loop looking for a hill */
	long next_hill_id = hill_id;
	short start_index = random_range(0, king_engine_num_hills);
	short i;

	for (i = 0; i < king_engine_num_hills; i++)
	{
		short hill_index = (start_index + i)%king_engine_num_hills;

		if (hill_id != king_engine_hills[hill_index])
			return king_engine_hills[hill_index];
	}

	/* January and the later Xbox build both leave the no-candidate result
	 * undefined. The caller expects maps to provide at least two hill ids. */
	return next_hill_id;
}

/* port: the hills Multi-Hill plays at once (king_variant.multi_hill: 2 to
5, else one) */
static long king_hills_wanted(
	void)
{
	long wanted = game_engine_get_variant()->game_engine_variant.king.multi_hill;

	return wanted >= 2 ? MIN(wanted, MAXIMUM_HILLS_AT_ONCE) : 1;
}

static boolean king_hill_in_play(
	long hill_id,
	short hill_count)
{
	short hill_index;

	for (hill_index = 0; hill_index < hill_count; hill_index++)
	{
		if (king_hills[hill_index].hill_id == hill_id)
			return TRUE;
	}

	return FALSE;
}

/* port: Multi-Hill's hills after the first: other hills of the map than
those in play, each with an area (find_hill finds its points), as many as
the map has up to the number wanted. Moving (the hills' minute is up), not
the ones they were where the map has others, as the first moves */
static void king_pick_extra_hills(
	boolean moving)
{
	long previous_ids[MAXIMUM_HILLS_AT_ONCE];
	short previous_count = king_hill_count;
	long wanted = king_hills_wanted();
	short hill_index;

	for (hill_index = 0; hill_index < MAXIMUM_HILLS_AT_ONCE; hill_index++)
		previous_ids[hill_index] = hill_index < previous_count ? king_hills[hill_index].hill_id : NONE;
	king_hill_count = 1;
	while (king_hill_count < wanted && king_engine_num_hills > 0)
	{
		struct king_hill *hill = &king_hills[king_hill_count];
		short start_index = random_range(0, king_engine_num_hills);
		boolean found = FALSE;
		short pass;

		/* (first a hill that was not in play, then any not in play) */
		for (pass = moving ? 0 : 1; pass < 2 && !found; pass++)
		{
			short i;

			for (i = 0; i < king_engine_num_hills && !found; i++)
			{
				long hill_id = king_engine_hills[(start_index + i)%king_engine_num_hills];
				boolean was_in_play = FALSE;
				short previous_index;

				for (previous_index = 0; previous_index < previous_count; previous_index++)
				{
					if (previous_ids[previous_index] == hill_id)
						was_in_play = TRUE;
				}
				if (king_hill_in_play(hill_id, king_hill_count) || (pass == 0 && was_in_play))
					continue;
				csmemset(hill, 0, sizeof(*hill));
				hill->hill_id = hill_id;
				hill->hill_previous_controller = NONE;
				hill->hill_state = king_hill_uncontrolled;
				find_hill(hill);
				found = hill->hill_point_count > 0;
			}
		}
		if (!found)
			break;
		king_hill_count++;
	}

	return;
}

/* port: whether the hills in play are others than those before (a map of
no more hills than are in play keeps them when they move) */
static boolean king_hills_changed(
	long const *previous_ids,
	short previous_count)
{
	short hill_index;

	if (previous_count != king_hill_count)
		return TRUE;
	for (hill_index = 0; hill_index < king_hill_count; hill_index++)
	{
		short previous_index;
		boolean was_in_play = FALSE;

		for (previous_index = 0; previous_index < previous_count; previous_index++)
			was_in_play |= previous_ids[previous_index] == king_hills[hill_index].hill_id;
		if (!was_in_play)
			return TRUE;
	}
	return FALSE;
}

/* port: king_globals' hill (January's one, which the host sends its
clients) from the first in play */
static void king_hills_to_globals(
	void)
{
	struct king_hill const *hill = &king_hills[0];

	king_globals.hill_id = hill->hill_id;
	king_globals.hill_point_count = hill->hill_point_count;
	csmemcpy(king_globals.hill_points, hill->hill_points, sizeof(king_globals.hill_points));
	csmemcpy(king_globals.convex_hull, hill->convex_hull, sizeof(king_globals.convex_hull));
	king_globals.hill_center = hill->hill_center;
	king_globals.hill_top = hill->hill_top;
	king_globals.hill_bottom = hill->hill_bottom;
	king_globals.hill_state = hill->hill_state;
	king_globals.hill_controlled_count = hill->hill_controlled_count;
	king_globals.hill_previous_controller = hill->hill_previous_controller;

	return;
}

/* ---------- engine table */

struct game_engine king_engine =
{
	"king",
	game_engine_king,
	king_engine_dispose,
	king_engine_initialize_for_new_map,
	king_engine_dispose_from_old_map,
	king_engine_player_added,
	king_engine_game_ending,
	king_engine_game_starting,
	king_engine_statistics_append,
	king_engine_handle_client_message,
	king_engine_handle_server_message,
	king_engine_pregame_post_rasterize,
	king_engine_post_rasterize,
	king_engine_player_update,
	NULL,
	NULL,
	NULL,
	king_engine_update,
	king_get_score,
	king_get_score_string,
	king_get_score_header_string,
	king_get_team_score_string,
	NULL,
	king_engine_player_damaged_player,
	king_engine_player_killed_player,
	king_engine_display_score,
	NULL,
	king_engine_prespawn_player_update,
	NULL,
	NULL,
	king_engine_goal_matches_player,
	NULL,
	NULL,
	NULL,
};

typedef char verify_king_network_state_size[
	sizeof(struct king_globals) + sizeof(struct king_extra_hills_network_state) <=
		GAME_ENGINE_MAXIMUM_NETWORK_STATE_SIZE ? 1 : -1];
typedef char verify_king_hill_points[
	MAXIMUM_HILL_POINTS == NUMBEROF(king_globals.hill_points) ? 1 : -1];

/* the distributed netcode (port/linux/game/network_distributed.c): the game
type's state the host sends its clients */
long game_engine_king_write_network_state(
	byte *buffer,
	long size)
{
	struct king_extra_hills_network_state extra_hills;
	short hill_index;

	if (size < (long)sizeof(king_globals))
		return 0;
	csmemcpy(buffer, &king_globals, sizeof(king_globals));
	/* port: Headhunter's skulls carried, in the bytes of on_the_hill, which
	no client reads (game_engine_king_read_network_state) */
	if (headhunter_enabled())
		headhunter_write_carried(buffer + offsetof(struct king_globals, on_the_hill), NUMBEROF(king_globals.on_the_hill));
	/* port: Multi-Hill's other hills after it (a game of one hill sends
	January's state alone, as older builds read it) */
	if (king_hill_count <= 1)
		return sizeof(king_globals);
	if (size < (long)(sizeof(king_globals) + sizeof(extra_hills)))
		return sizeof(king_globals);
	csmemset(&extra_hills, 0, sizeof(extra_hills));
	extra_hills.hill_count = king_hill_count - 1;
	for (hill_index = 1; hill_index < king_hill_count; hill_index++)
		extra_hills.hill_ids[hill_index - 1] = king_hills[hill_index].hill_id;
	csmemcpy(buffer + sizeof(king_globals), &extra_hills, sizeof(extra_hills));
	return sizeof(king_globals) + sizeof(extra_hills);
}

/* a client: the sounds of a team's score passing from previous_score to
score (the host's as king_engine_player_update plays them each tick) */
static void king_client_score_sounds(
	long team_index,
	long previous_score,
	long score)
{
	long score_to_win = game_engine_get_variant()->universal_variant.score_to_win*TICKS_PER_MINUTE;

	if (score <= previous_score || previous_score < 0)
		return;
	if (previous_score < score_to_win - HILL_30_SECOND_WARNING &&
		score >= score_to_win - HILL_30_SECOND_WARNING)
	{
		if (game_engine_has_teams())
		{
			game_engine_play_multiplayer_sound(
				team_index ?
					_multiplayer_sound_blue_30_seconds :
					_multiplayer_sound_red_30_seconds);
		}
		else
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_30_seconds);
		}
	}
	if (previous_score < score_to_win - HILL_60_SECOND_WARNING &&
		score >= score_to_win - HILL_60_SECOND_WARNING)
	{
		if (game_engine_has_teams())
		{
			game_engine_play_multiplayer_sound(
				team_index ?
					_multiplayer_sound_blue_60_seconds :
					_multiplayer_sound_red_60_seconds);
		}
		else
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_60_seconds);
		}
	}
	if (score / HILL_SCORE_SOUND_INTERVAL > previous_score / HILL_SCORE_SOUND_INTERVAL &&
		score < score_to_win)
	{
		game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer_end);
	}

	return;
}

/* a client takes the host's scores and which hill it is, and finds the
hill's points itself (not the host's count of them, which the hill's
drawing indexes by), and who is on the hill and the hill's state (which
king_calculate_hill_state keeps from what it sees, sounding as it changes) */
boolean game_engine_king_read_network_state(
	byte const *buffer,
	long size,
	boolean first)
{
	struct king_globals state;
	struct king_extra_hills_network_state extra_hills;
	boolean hills_moved = FALSE;
	long team_index;
	short hill_index;

	/* port: and Multi-Hill's other hills after it */
	csmemset(&extra_hills, 0, sizeof(extra_hills));
	if (size == (long)(sizeof(state) + sizeof(extra_hills)))
		csmemcpy(&extra_hills, buffer + sizeof(state), sizeof(extra_hills));
	else if (size != (long)sizeof(state))
		return FALSE;
	csmemcpy(&state, buffer, sizeof(state));
	if (!VALID_INDEX(extra_hills.hill_count, MAXIMUM_HILLS_AT_ONCE))
		return FALSE;
	/* port: and Headhunter's skulls carried (game_engine_king_write_network_state) */
	if (headhunter_enabled())
		headhunter_read_carried((byte const *)state.on_the_hill, NUMBEROF(state.on_the_hill));
	for (team_index = 0; team_index < (long)NUMBEROF(state.score); team_index++)
	{
		if (!first)
			king_client_score_sounds(team_index, king_globals.score[team_index], state.score[team_index]);
	}
	csmemcpy(king_globals.score, state.score, sizeof(king_globals.score));
	csmemcpy(king_globals.score_tick, state.score_tick, sizeof(king_globals.score_tick));
	king_globals.hill_timer = state.hill_timer;
	if (state.hill_id != king_hills[0].hill_id)
	{
		king_hills[0].hill_id = state.hill_id;
		find_hill(&king_hills[0]);
		hills_moved = TRUE;
	}
	for (hill_index = 1; hill_index <= extra_hills.hill_count; hill_index++)
	{
		struct king_hill *hill = &king_hills[hill_index];
		long hill_id = extra_hills.hill_ids[hill_index - 1];

		if (hill_index < king_hill_count && hill->hill_id == hill_id)
			continue;
		csmemset(hill, 0, sizeof(*hill));
		hill->hill_id = hill_id;
		hill->hill_previous_controller = NONE;
		hill->hill_state = king_hill_uncontrolled;
		find_hill(hill);
		hills_moved = TRUE;
	}
	if (king_hill_count != extra_hills.hill_count + 1)
		hills_moved = TRUE;
	king_hill_count = (short)(extra_hills.hill_count + 1);
	king_hills_to_globals();
	if (hills_moved && !first)
		game_engine_play_multiplayer_sound(_multiplayer_sound_hill_move);
	return TRUE;
}
