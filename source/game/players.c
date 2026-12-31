/*
PLAYERS.C

symbols in this file:
000A9470 0070:
	_players_initialize (0000)
000A94E0 00b0:
	_players_initialize_for_new_map (0000)
000A9590 0020:
	_players_dispose_from_old_map (0000)
000A95B0 0030:
	_players_dispose (0000)
000A95E0 0020:
	_machine_get_player_list (0000)
000A9600 0050:
	_machine_add_player (0000)
000A9650 0060:
	_local_player_exists (0000)
000A96B0 0050:
	_find_unused_local_player_index (0000)
000A9700 0020:
	_player_delete (0000)
000A9720 0010:
	_players_get_respawn_failure (0000)
000A9730 0050:
	_local_player_get_player_index (0000)
000A9780 00a0:
	_local_player_set_player_index (0000)
000A9820 0010:
	_local_player_count (0000)
000A9830 0040:
	_local_player_get_next (0000)
000A9870 0050:
	_player_index_from_unit_index (0000)
000A98C0 0090:
	_player_died (0000)
000A9950 0010:
	_players_are_all_dead (0000)
000A9960 00c0:
	_players_set_local_player_unit (0000)
000A9A20 0010:
	_players_get_combined_pvs_local (0000)
000A9A30 0010:
	_players_get_combined_pvs (0000)
000A9A40 0020:
	_player_input_enable (0000)
000A9A60 0020:
	_player_input_enabled (0000)
000A9A80 00f0:
	_any_player_is_in_the_air (0000)
000A9B70 0050:
	_any_player_is_dead (0000)
000A9BC0 0040:
	_is_player_in_trigger (0000)
000A9C00 00e0:
	_player_pseudo_kill (0000)
000A9CE0 0120:
	_player_control_fix_for_loaded_game_state (0000)
000A9E00 0050:
	_player_get_starting_location_count (0000)
000A9E50 00c0:
	_player_get_starting_location (0000)
000A9F10 0070:
	_placement_data_set_change_color (0000)
000A9F80 0070:
	_create_weapon (0000)
000A9FF0 0170:
	_players_compute_combined_pvs (0000)
000AA160 0020:
	_players_compute_local_player_count (0000)
000AA180 0010:
	_player_examine_nearby_unit (0000)
000AA190 0090:
	_unit_should_autopick_weapon (0000)
000AA220 0020:
	_player_reset_action_result (0000)
000AA240 00c0:
	_player_handle_weapon_swap (0000)
000AA300 00b0:
	_player_over_shield_screen_effect (0000)
000AA3B0 00b0:
	_player_active_camo_screen_effect (0000)
000AA460 0090:
	_player_health_pack_screen_effect (0000)
000AA4F0 0040:
	_player_powerup_on (0000)
000AA530 0030:
	_player_powerup_additional (0000)
000AA560 0030:
	_player_powerup_off (0000)
000AA590 0070:
	_players_handle_deleted_object (0000)
000AA600 0020:
	_random_direction3d (0000)
000AA620 0040:
	_valid_real_vector2d (0000)
000AA660 0120:
	_player_new (0000)
000AA780 0150:
	_player_add_equipment (0000)
000AA8D0 0110:
	_player_aiming_vector_from_facing (0000)
000AA9E0 0510:
	_player_teleport_internal (0000)
000AAEF0 0060:
	_player_teleport (0000)
000AAF50 00d0:
	_find_best_starting_location_index (0000)
000AB020 0330:
	_player_spawn (0000)
000AB350 00f0:
	_player_set_action_result (0000)
000AB440 0250:
	_player_handle_action (0000)
000AB690 00f0:
	_player_handle_powerup (0000)
000AB780 00a0:
	_player_handle_powerup_minor (0000)
000AB820 0070:
	_player_update_powerups (0000)
000AB890 01a0:
	_players_debug_render (0000)
000ABA30 0090:
	_debug_player_teleport (0000)
000ABAC0 01d0:
	_players_respawn_coop (0000)
000ABC90 0140:
	_player_teleport_on_bsp_switch (0000)
000ABDD0 02e0:
	_players_reconnect_to_structure_bsp (0000)
000AC0B0 01c0:
	_player_examine_nearby_vehicle (0000)
000AC270 00b0:
	_player_examine_nearby_device (0000)
000AC320 0150:
	_player_handle_powerup_equipment (0000)
000AC470 06e0:
	_players_update_before_game (0000)
000ACB50 0320:
	_player_examine_nearby_item (0000)
000ACE70 00f0:
	_player_examine_nearby_objects (0000)
000ACF60 0330:
	_players_update_after_game (0000)
0025CED8 006c:
	_adjustment_weights (0000)
0025CF44 001a:
	??_C@_0BK@OOAKICCI@players_update_after_game?$AA@ (0000)
0025CF60 001b:
	??_C@_0BL@FKGHDGFM@players_update_before_game?$AA@ (0000)
0025CF7C 0010:
	??_C@_0BA@CEEHCBBD@players?5globals?$AA@ (0000)
0025CF8C 0006:
	??_C@_05EINLALJG@teams?$AA@ (0000)
0025CF94 0008:
	??_C@_07BCGOFIOM@players?$AA@ (0000)
0025CF9C 001a:
	??_C@_0BK@CGPNFENM@failed?5to?5create?5a?5player?$AA@ (0000)
0025CFB8 001e:
	??_C@_0BO@IAEAGICD@c?3?2halo?2SOURCE?2game?2players?4c?$AA@ (0000)
0025CFD8 004f:
	??_C@_0EP@PCIBAKOM@local_player_index?$DO?$DNNONE?5?$CG?$CG?5loca@ (0000)
0025D028 009b:
	??_C@_0JL@EEPEKCFO@tried?5to?5fix?5broken?5player?5contr@ (0000)
0025D0C8 0069:
	??_C@_0GJ@LOLKJFPO@failed?5to?5correct?5player?5control@ (0000)
0025D134 0031:
	??_C@_0DB@FKMNJOMP@corrected?5player?5control?5for?5res@ (0000)
0025D168 0070:
	??_C@_0HA@DONIDEOA@?$CI?$CIlocal_player_index?$DO?$DN0?$CJ?5?$CG?$CG?5?$CIloc@ (0000)
0025D1D8 002b:
	??_C@_0CL@OKOJEGMM@Could?5not?5attach?5starting?5weapon@ (0000)
0025D204 0021:
	??_C@_0CB@EBNMJKAL@player?9?$DOlocal_player_index?$CB?$DNNONE@ (0000)
0025D228 002f:
	??_C@_0CP@BNOOKFKL@couldn?8t?5teleport?5player?5into?5a?5@ (0000)
0025D258 0019:
	??_C@_0BJ@LHNHGGK@player?9?$DOunit_index?$CB?$DNNONE?$AA@ (0000)
0025D274 0006:
	??_C@_05MHMEBBGO@scale?$AA@ (0000)
0025D27C 0025:
	??_C@_0CF@PKKNMABJ@magnitude3d?$CI?$CGbest_adjustment_vec@ (0000)
0025D2A4 0032:
	??_C@_0DC@CLGKJEDK@source_unit_index?$DN?$DNNONE?5?$HM?$HM?5local@ (0000)
0025D2D8 0008:
	__real@3fe6a09e60000000 (0000)
0025D2E0 003a:
	??_C@_0DK@GFFNPIMP@powerup_type?$DO?$DN0?5?$CG?$CG?5powerup_type?$DM@ (0000)
0025D31C 0016:
	??_C@_0BG@HMDKOAOM@no?5players?5in?5the?5bsp?$AA@ (0000)
0025D334 0013:
	??_C@_0BD@ELAHGGCE@seat_index?5?$CB?$DN?5NONE?$AA@ (0000)
0025D348 0046:
	??_C@_0EG@POGHKPOA@?$CINONE?5?$DN?$DN?5control_data?4zoom_level@ (0000)
0025D390 008c:
	??_C@_0IM@DKBPHNBM@?$CINONE?5?$DN?$DN?5control_data?4grenade_in@ (0000)
0025D420 0085:
	??_C@_0IF@OCHKLACI@?$CINONE?5?$DN?$DN?5control_data?4weapon_ind@ (0000)
0025D4A8 004c:
	??_C@_0EM@ECBIAFIL@?$CINONE?5?$DN?$DN?5action?9?$DOdesired_zoom_le@ (0000)
0025D4F8 0095:
	??_C@_0JF@HCBNBPOG@?$CINONE?5?$DN?$DN?5action?9?$DOdesired_grenade@ (0000)
0025D590 008e:
	??_C@_0IO@DMKDCDID@?$CINONE?5?$DN?$DN?5action?9?$DOdesired_weapon_@ (0000)
0025D620 0018:
	??_C@_0BI@GKAKFFBF@action?9?$DOprimary_trigger?$AA@ (0000)
0025D638 0027:
	??_C@_0CH@OILDLPCJ@?$CFs?3?5assert_valid_real_vector2d?$CI?$CF@ (0000)
0025D660 0012:
	??_C@_0BC@MPDBBHIH@?$CGaction?9?$DOthrottle?$AA@ (0000)
0025D674 001b:
	??_C@_0BL@PMBMFGJI@action?9?$DOdesired_facing?4yaw?$AA@ (0000)
0025D690 001d:
	??_C@_0BN@NJOPCJPO@action?9?$DOdesired_facing?4pitch?$AA@ (0000)
0025D6B0 0042:
	??_C@_0EC@JMPLFNIK@action_index?$DO?$DN0?5?$CG?$CG?5action_index?$DM@ (0000)
0025D6F4 003b:
	??_C@_0DL@NOPAIALJ@?$CB?$CB?$CBWARNING?$CB?$CB?$CB?5teleported?5player?5@ (0000)
0025D730 0004:
	__real@3c360b61 (0000)
002DEE08 0c18:
	_players_static_data (0000)
00453408 005d:
	_machine_to_player_table (0000)
	_debug_render_player_teleport (005c)
*/

/* ---------- headers */

#include "cseries.h"
#include "mcc_player.h" /* port: port/linux/game/mcc_player.h */
#include "infection.h" /* port: port/linux/game/infection.c */
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_scenario_definitions.h"
#include "camera/observer.h"
#include "data.h"
#include "devices/devices.h"
#include "network_coop.h" /* port: port/linux/game/network_coop.c */
#include "bots.h" /* port: port/linux/game/bots.c */
#include "server_team_switch.h" /* port: port/linux/game/server_team_switch.c */
#include "cutscene/cinematics.h" /* port: network co-op's first spawns */
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game.h"
#include "game/game_globals.h"
#include "game_engine.h"
#include "input.h"
#include "interface/hud.h"
#include "interface/hud_messaging.h"
#include "interface/hud_unit.h"
#include "interface/hud_weapon.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "items/equipment.h"
#include "items/equipment_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/main.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "physics/collisions.h"
#include "real_math.h"
#include "render/render_debug.h"
#include "players.h"
#include "player_queues_new.h"
#include "objects/objects.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "objects/object_definitions.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include "mcc_seats.h" /* port: port/linux/game/mcc_seats.c */

/* network_game_globals.c's */
boolean network_game_distributed_client(void);
/* port/linux/game/network_distributed.c's */
void network_distributed_player_picked_up(long player_index, short kind, long definition_index, short count);
/* port/linux/game/network_objects.c's */
void network_objects_client_picked_up_weapon(short local_player_index, long unit_index, long definition_index);
/* game_sound.c's */
long unspatialized_impulse_sound_new(long sound_definition_index, real scale);

/* what a player picked up, for the distributed netcode's client whose
player it is: the host decides the pickup, the client shows it
(network_player_show_pickup) */
enum
{
	_network_pickup_weapon,
	_network_pickup_ammunition,
	_network_pickup_grenade,
	_network_pickup_equipment,
	_network_pickup_powerup,
};

#define player_network_picked_up(player, player_index, kind, definition_index, count) \
	if ((player)->local_player_index == NONE) \
		network_distributed_player_picked_up(player_index, kind, definition_index, count)

static void network_player_log_idle_action(long player_index, unsigned long control_flags);

/* whether this machine decides pickups: not a client of the distributed
netcode, whose players' weapons, grenades and power-ups are the host's
(port/linux/game/network_distributed.c) */
#define players_decide_pickups() (!network_game_distributed_client())

/* ---------- constants */

enum
{
	/* the native builds' session limits (port/linux/include/halo_port_limits.h) */
	NETWORK_GAME_MAXIMUM_PLAYER_COUNT = HALO_PORT_MAXIMUM_NETWORK_PLAYERS,
	MAXIMUM_NETWORK_MACHINE_COUNT = HALO_PORT_MAXIMUM_NETWORK_MACHINES,
	MULTIPLAYER_GAME_TEXT_YOU_WERE_TELEFRAGGED = 183,
	_collision_test_for_player_teleport_flags =
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit) |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_scenery_bit),
	_object_mask_player_interaction =
		_object_mask_unit |
		_object_mask_item |
		_object_mask_control
};

/* port: network_distributed.c's arrays of MAXIMUM_TRACKED_PLAYERS are indexed
by a player's datum index */
typedef char player_data_maximum_count_assert[
	NETWORK_GAME_MAXIMUM_PLAYER_COUNT == HALO_PORT_MAXIMUM_NETWORK_PLAYERS ? 1 : -1];

/* ---------- macros */

/* ---------- structures */

/* These scenario records are consumed only by Players.  The broader scenario
   header intentionally cannot own them yet: older consumers still carry their
   own incompatible partial definitions. */
struct scenario_bsp_switch_trigger_volume
{
	short trigger_volume_index;
	short source_structure_bsp_index;
	short destination_structure_bsp_index;
	short cutscene_flag_index;
};

struct unit_control_data
{
	char animation_state;
	char aiming_speed;
	word control_flags;
	short weapon_index;
	short grenade_index;
	short zoom_level;
	short pad;
	real_vector3d throttle;
	real primary_trigger;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
};

typedef char unit_control_data_size_assert[
	sizeof(struct unit_control_data) == 0x40 ? 1 : -1];

/* Players needs the vehicle control prefix only.  VEHICLES.C owns the full
   runtime datum, which has not yet been made a shared definition. */
struct _players_vehicle_datum
{
	word flags;
	short unknown426;
	byte unknown_state;
	char approach_type;
	byte unknown42A;
	byte unused42B;
};

struct players_vehicle_datum
{
	long definition_index;
	struct _object_datum object;
	struct _unit_datum unit;
	struct _players_vehicle_datum vehicle;
};

struct player_screen_flash_parameters
{
	short type;
	word pad;
	real maximum_intensity;
	real red;
	real green;
	real duration;
};

struct players_static_data
{
	struct profile_section update_before_game_profile;
	struct profile_section update_after_game_profile;
	struct player_screen_flash_parameters screen_flash_parameters[2];
};

typedef char players_static_data_size_assert[
	sizeof(struct players_static_data) == 0xC18 ? 1 : -1];
typedef char players_static_data_screen_flash_offset_assert[
	offsetof(struct players_static_data, screen_flash_parameters) == 0xBF0 ? 1 : -1];

/* ---------- prototypes */

static boolean players_respawn_network_coop(
	boolean first_spawn);
static struct player_starting_location const *players_coop_spawn_location(
	struct player_starting_location *location);
static long is_player_in_trigger(
	short bsp_switch_trigger_volume_index,
	long object_index);
static void player_reset_action_result(
	long player_index);
static boolean player_handle_weapon_swap(
	long player_index);
static void player_over_shield_screen_effect(
	long player_index);
static void player_active_camo_screen_effect(
	long player_index);
static void player_health_pack_screen_effect(
	long player_index);
static void player_powerup_on(
	long player_index,
	short powerup_type);
static void player_powerup_additional(
	long player_index,
	short powerup_type);
static void player_powerup_off(
	long player_index,
	short powerup_type);
static void player_set_action_result(
	long player_index,
	short action_result,
	long object_index,
	short seat_index);
static boolean player_handle_action(
	long player_index);
static void player_update_powerups(
	long player_index);
static void player_examine_nearby_vehicle(
	long player_index,
	long vehicle_index);
static void player_examine_nearby_item(
	long player_index,
	long item_index);
static void player_examine_nearby_objects(
	long player_index);
static void player_teleport_on_bsp_switch(
	long player_index,
	long source_unit_index,
	real_point3d const *position);
static void player_handle_powerup_equipment(
	long player_index,
	long equipment_index);

/* ---------- globals */

/* port: network co-op timers, by player absolute index. Each holds the
game time plus one at which something started, or 0 when it isn't happening.
spawnable_since: when the player became somewhere others can spawn beside
(player_spawnable_beside); they wait a while after (players_coop_room_to_spawn). */
static struct
{
	long spawnable_since[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	/* when the dead started waiting for a safe teammate to respawn beside */
	long respawn_wait_since;
	/* when each player's unit left the loaded structure BSP */
	long stranded_since[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	/* the structure BSP loaded, and when it last switched, by a trigger,
	a script or a skipped cutscene (players_coop_bsp_switch_ready) */
	short structure_bsp_index;
	long bsp_switch_time;
	/* a script's switch_bsp made for the players of a trigger volume, and
	the BSP it switched from (players_coop_script_bsp_switch_allowed) */
	boolean script_switch_held;
	short script_switch_volume;
	short script_switch_from;
	boolean script_switch_logged;
	/* when each local player was last told the host's crossing switches
	the BSP (players_coop_show_host_wait) */
	long host_wait_message_times[MAXIMUM_LOCAL_PLAYERS];
	/* where each player last stood on the ground, and on which BSP: where
	everyone comes back when the last checkpoint was on another one */
	short ground_structure_bsp_index;
	boolean has_ground_position[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	real_point3d ground_positions[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
} players_coop_state;

/* port: where each player was at the last checkpoint, in network co-op
(players_note_checkpoint) */
static struct
{
	boolean valid;
	short structure_bsp_index;
	boolean has_position[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	real_point3d positions[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
} players_checkpoint;

struct players_globals *players_globals;
struct data_array *team_data;
struct data_array *player_data;
static long machine_to_player_table[MAXIMUM_NETWORK_MACHINE_COUNT][MAXIMUM_LOCAL_PLAYERS] = { 0 };
static boolean players_lost_map_started = FALSE;
static short over_shield_screen_flash_fade_function = 0;
static real over_shield_screen_flash_alpha = 0.f;
static real over_shield_screen_flash_green = 0.f;
static short active_camo_screen_flash_fade_function = 0;
static real active_camo_screen_flash_alpha = 0.f;
static real active_camo_screen_flash_blue = 0.f;
boolean debug_render_player_teleport = FALSE;
static struct players_static_data players_static_data =
{
	{ "players_update_before_game", NONE, TRUE },
	{ "players_update_after_game", NONE, TRUE },
	{
		{ 5, 0, 1.0f, 0.8f, 0.8f, 2.0f },
		{ 2, 0, 1.0f, 0.35f, 0.35f, 2.0f },
	},
};

/* January owns this nine-point co-op teleport search table in Players.obj
   .rdata (0x6C bytes, no relocations); HCEA independently authenticates the
   name, element type, and values. */
static real_point3d const adjustment_weights[9] =
{
	{ { 1.f, 0.f, 0.f } },
	{ { 0.f, 1.f, 0.f } },
	{ { 0.f, -1.f, 0.f } },
	{ { 0.70710677f, -0.70710677f, 0.f } },
	{ { 0.70710677f, 0.70710677f, 0.f } },
	{ { 0.57735026f, 0.57735026f, 0.57735026f } },
	{ { 0.57735026f, 0.57735026f, -0.57735026f } },
	{ { 0.57735026f, -0.57735026f, 0.57735026f } },
	{ { 0.57735026f, -0.57735026f, -0.57735026f } },
};

#define PLAYERS_UPDATE_BEFORE_GAME_PROFILE \
	(players_static_data.update_before_game_profile)
#define PLAYERS_UPDATE_AFTER_GAME_PROFILE \
	(players_static_data.update_after_game_profile)

/* ---------- public code */

void players_initialize(
	void)
{
	player_data = game_state_data_new(
		"players",
		/* a player's datum index is also its action slot in every update */
		NETWORK_GAME_MAXIMUM_PLAYER_COUNT,
		sizeof(struct player_datum));
	team_data = game_state_data_new(
		"teams",
		16,
		0x40);
	players_globals = (struct players_globals *)game_state_malloc(
		"players globals",
		NULL,
		sizeof(struct players_globals));

	csmemset(
		players_globals->local_players,
		NONE,
		sizeof(players_globals->local_players));
	players_globals->unknown0 = NONE;
	players_globals->local_player_count = 0;

	player_control_initialize();

	return;
}

void players_initialize_for_new_map(
	void)
{
	player_control_dispose();
	csmemset(
		players_globals,
		0,
		sizeof(struct players_globals));
	csmemset(
		players_globals->local_players,
		NONE,
		sizeof(players_globals->local_players));
	csmemset(
		players_globals->dead_units,
		NONE,
		sizeof(players_globals->dead_units));
	players_globals->unknown0 = NONE;
	players_globals->input_disabled = FALSE;
	players_globals->double_speed_ticks = 0;
	players_globals->all_dead = FALSE;
	players_globals->pending_teleport_starting_location_index = NONE;
	players_globals->respawn_failure = 0;
	/* port: a new map has no network co-op checkpoint yet */
	csmemset(&players_checkpoint, 0, sizeof(players_checkpoint));
	csmemset(&players_coop_state, 0, sizeof(players_coop_state));
	data_make_valid(player_data);
	data_make_valid(team_data);
	csmemset(
		machine_to_player_table,
		NONE,
		sizeof(machine_to_player_table));
	/* port: the bots of local games (port/linux/game/bots.c) */
	bots_initialize_for_new_map();
	/* port: a dedicated server's !switch: no cooldown or move is kept from
	the last map, whose player indices this map's reuse
	(server_team_switch.c) */
	server_team_switch_initialize_for_new_map();

	return;
}

void players_dispose_from_old_map(
	void)
{
	/* port: the bots of local games (port/linux/game/bots.c) */
	bots_dispose_from_old_map();
	data_make_invalid(player_data);
	data_make_invalid(team_data);

	return;
}

void players_dispose(
	void)
{
	if (player_data)
		player_data = NULL;
	if (team_data)
		team_data = NULL;
	if (players_globals)
		players_globals = NULL;

	return;
}

long *machine_get_player_list(
	long machine_index)
{
	return machine_to_player_table[DATUM_INDEX_TO_ABSOLUTE_INDEX(machine_index)];
}

boolean local_player_exists(
	long local_player_index)
{
	boolean result;
	struct player_datum *player;
	struct data_iterator iterator;

	result = FALSE;
	data_iterator_new(
		&iterator,
		player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player->local_player_index == local_player_index)
		{
			result = TRUE;
			break;
		}
	}

	return result;
}

long find_unused_local_player_index(
	void)
{
	long index;
	long result;

	result = NONE;
	for (index = 0; index < MAXIMUM_LOCAL_PLAYERS; index++)
	{
		if (input_has_gamepad((short)index) && !local_player_exists(index))
		{
			result = index;
			break;
		}
	}

	if (result == NONE)
	{
		for (index = 0; index < MAXIMUM_LOCAL_PLAYERS; index++)
		{
			if (!local_player_exists(index))
			{
				result = index;
				break;
			}
		}
	}

	return result;
}

void player_delete(
	long player_index)
{
	datum_delete(
		player_data,
		player_index);

	return;
}

short players_get_respawn_failure(
	void)
{
	return players_globals->respawn_failure;
}

long local_player_get_player_index(
	short local_player_index)
{
	match_assert(
		"c:\\halo\\SOURCE\\game\\players.c",
		943,
		local_player_index>=NONE && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	if (local_player_index == NONE)
		return NONE;

	return players_globals->local_players[local_player_index];
}

void local_player_set_player_index(
	short local_player_index,
	long player_index)
{
	long previous_player_index;

	match_assert(
		"c:\\halo\\SOURCE\\game\\players.c",
		952,
		local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	previous_player_index = players_globals->local_players[local_player_index];
	if (previous_player_index != NONE)
		player_get(previous_player_index)->local_player_index = NONE;

	players_globals->local_players[local_player_index] = player_index;

	if (player_index != NONE)
	{
		player_get(players_globals->local_players[local_player_index])->local_player_index =
			local_player_index;
	}

	return;
}

short local_player_count(
	void)
{
	return players_globals->local_player_count;
}

/* port: local_player_count, 0 before the players' globals are made (the
input's first polls ask it: port/linux/game/menu_functions.c's
pc_menu_split_players) */
short players_port_local_player_count(
	void)
{
	return players_globals ? players_globals->local_player_count : 0;
}

short local_player_get_next(
	short local_player_index)
{
	short result;
	short index;

	result = NONE;
	for (index = 0; index < MAXIMUM_LOCAL_PLAYERS; index++)
	{
		if (players_globals->local_players[index] != NONE &&
			index > local_player_index &&
			(index < result || result == NONE))
		{
			result = index;
		}
	}

	return result;
}

long player_index_from_unit_index(
	long unit_index)
{
	long player_index;
	struct player_datum *player;
	struct data_iterator iterator;

	player_index = NONE;
	data_iterator_new(
		&iterator,
		player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index == unit_index)
			player_index = iterator.datum_index;
	}

	return player_index;
}

void player_died(
	long player_index)
{
	struct player_datum *player;
	struct player_datum *other_player;
	struct data_iterator iterator;

	player = player_get(player_index);
	player->dead_unit_index = player->unit_index;
	player->unit_index = NONE;
	if (player->local_player_index != NONE)
	{
		player_control_new_unit(
			player->local_player_index,
			NONE);
	}

	players_globals->all_dead = TRUE;
	data_iterator_new(
		&iterator,
		player_data);
	while ((other_player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (other_player->unit_index != NONE)
			players_globals->all_dead = FALSE;
	}

	return;
}

void players_set_local_player_unit(
	short local_player_index,
	long unit_index)
{
	long old_unit_index;
	long player_index;
	struct player_datum *player;
	struct unit_datum *unit;

	old_unit_index = player_control_get_unit_index(local_player_index);
	match_assert(
		"c:\\halo\\SOURCE\\game\\players.c",
		1060,
		game_connection()==_game_connection_local);

	if (old_unit_index != NONE)
	{
		unit = unit_get(old_unit_index);
		unit->unit.player_index = NONE;
		unit_set_actively_controlled(old_unit_index, FALSE);
	}

	if (unit_index != NONE)
	{
		unit = unit_get(unit_index);
		unit_set_actively_controlled(unit_index, TRUE);
		unit->unit.player_index = local_player_get_player_index(local_player_index);
	}

	player_index = local_player_get_player_index(local_player_index);
	player = player_get(player_index);
	player->unit_index = unit_index;
	player->dead_unit_index = NONE;
	player_control_new_unit(local_player_index, unit_index);

	return;
}

boolean players_are_all_dead(
	void)
{
	return players_globals->all_dead;
}

unsigned long const *players_get_combined_pvs_local(
	void)
{
	return players_globals->combined_pvs_local;
}

unsigned long const *players_get_combined_pvs(
	void)
{
	return players_globals->combined_pvs;
}

void player_input_enable(
	boolean enable)
{
	players_globals->input_disabled = !enable;

	return;
}

boolean player_input_enabled(
	void)
{
	return !players_globals->input_disabled;
}

boolean any_player_is_in_the_air(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	struct unit_datum *unit;
	struct object_datum *root_object;
	struct players_vehicle_datum *vehicle;
	struct unit_definition *vehicle_definition;
	long root_object_index;

	data_iterator_new(&iterator, player_data);
	while (player = data_iterator_next(&iterator))
	{
		if (player->unit_index == NONE)
			continue;

		unit = unit_get(player->unit_index);
		root_object_index = object_get_ultimate_parent(player->unit_index);
		root_object = object_get(root_object_index);
		if (TEST_FLAG(root_object->object.flags, _object_outside_of_map_bit))
			return TRUE;

		if (unit->object.parent_object_index == NONE)
		{
			if (unit->object.type == _object_type_biped)
			{
				if (biped_flying_through_air(player->unit_index))
					return TRUE;
				continue;
			}
			if (unit->object.type != _object_type_vehicle)
				continue;
			vehicle = (struct players_vehicle_datum *)unit;
		}
		else
		{
			vehicle = (struct players_vehicle_datum *)object_try_and_get_and_verify_type(
				unit->object.parent_object_index,
				_object_mask_vehicle);
			if (!vehicle)
				continue;
			vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			if (!TEST_FLAG(
					vehicle_definition->unit.flags,
					_unit_causes_passenger_dialogue_bit))
			{
				continue;
			}
		}

		if (vehicle->vehicle.unknown_state > 2)
			return TRUE;
	}

	return FALSE;
}

boolean any_player_is_dead(
	void)
{
	struct player_datum *player;
	struct data_iterator iterator;

	data_iterator_new(
		&iterator,
		player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		/* port: ignore co-op players still waiting for the first checkpoint,
		or the checkpoint that lets them in could never be saved */
		if (player->unit_index == NONE && !players_coop_waiting_to_start(iterator.datum_index))
			return TRUE;
	}

	return FALSE;
}

void player_control_fix_for_loaded_game_state(
	void)
{
	struct player_datum *player;
	long player_index;
	short controller_local_player_index;
	short local_player_index;

	local_player_index = 0;
	controller_local_player_index =
		player_ui_get_single_player_local_player_controller(0);
	if (controller_local_player_index == NONE)
		controller_local_player_index = 0;

	if (local_player_get_player_index(controller_local_player_index) == NONE)
	{
		if (player_spawn_count == 1)
		{
			for (local_player_index = 0;
				local_player_index < MAXIMUM_LOCAL_PLAYERS;
				local_player_index++)
			{
				match_assert(
					"c:\\halo\\SOURCE\\game\\players.c",
					943,
					local_player_index>=NONE &&
						local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
				player_index = local_player_index == NONE
					? NONE
					: players_globals->local_players[local_player_index];
				if (player_index != NONE)
				{
					player = player_get(player_index);
					local_player_set_player_index(local_player_index, NONE);
					player_control_new_unit(local_player_index, NONE);
					local_player_set_player_index(
						controller_local_player_index,
						player_index);
					player_control_new_unit(
						controller_local_player_index,
						player->unit_index);
					hud_fix_weapon_data(
						local_player_index,
						controller_local_player_index);
					hud_fix_unit_data(
						local_player_index,
						controller_local_player_index);
					error(2, "corrected player control for restored saved game");
					break;
				}
			}

			if (local_player_index == MAXIMUM_LOCAL_PLAYERS)
			{
				error(2,
					"failed to correct player control for restored saved game... probably won't be able to control the player");
			}
		}
		else
		{
			error(2,
				"tried to fix broken player control for a game w/ player_spawn_count= %d... but we don't allow restored games for anything other than player_spawn_count= 1",
				player_spawn_count);
		}
	}

	return;
}

short player_get_starting_location_count(
	void)
{
	struct scenario *scenario;
	struct encounter_definition *encounter;
	short starting_location_count;

	scenario = global_scenario_get();
	starting_location_count = scenario->players.count;
	if (ai_debug.selected_squad_index != NONE)
	{
		encounter = TAG_BLOCK_GET_ELEMENT(
			&scenario->ai_encounters,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index),
			struct encounter_definition);
		if (encounter->player_starting_locations.count > 0)
			starting_location_count = encounter->player_starting_locations.count;
	}

	return starting_location_count;
}

struct player_starting_location *player_get_starting_location(
	short starting_location_index)
{
	struct scenario *scenario;
	struct encounter_definition *encounter;
	struct player_starting_location *starting_location;
	short structure_bsp_reference_index;

	scenario = global_scenario_get();
	starting_location = NULL;
	if (starting_location_index >= 0 && starting_location_index < scenario->players.count)
	{
		starting_location = TAG_BLOCK_GET_ELEMENT(
			&scenario->players,
			starting_location_index,
			struct player_starting_location);
	}

	if (ai_debug.selected_squad_index != NONE)
	{
		encounter = TAG_BLOCK_GET_ELEMENT(
			&scenario->ai_encounters,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index),
			struct encounter_definition);

		if (starting_location_index >= 0 &&
			starting_location_index < encounter->player_starting_locations.count)
		{
			starting_location = TAG_BLOCK_GET_ELEMENT(
				&encounter->player_starting_locations,
				starting_location_index,
				struct player_starting_location);
			structure_bsp_reference_index = encounter->runtime_structure_bsp_reference_index;
			if (structure_bsp_reference_index >= 0 &&
				structure_bsp_reference_index < scenario->structure_bsp_references.count)
			{
				starting_location->structure_bsp_reference_index = structure_bsp_reference_index;
			}
		}
	}

	return starting_location;
}

static long is_player_in_trigger(
	short bsp_switch_trigger_volume_index,
	long object_index)
{
	struct scenario_bsp_switch_trigger_volume *bsp_switch_trigger_volume;

	if (bsp_switch_trigger_volume_index != NONE)
	{
		bsp_switch_trigger_volume = TAG_BLOCK_GET_ELEMENT(
			&global_scenario_get()->bsp_switch_trigger_volumes,
			bsp_switch_trigger_volume_index,
			struct scenario_bsp_switch_trigger_volume);
		if (scenario_trigger_volume_test_object(
			bsp_switch_trigger_volume->trigger_volume_index,
			object_index))
		{
			return TRUE;
		}
	}

	return FALSE;
}

void placement_data_set_change_color(
	struct object_placement_data *placement_data,
	real_rgb_color const *change_color)
{
	placement_data->change_colors[_object_change_color_a] = *change_color;
	placement_data->change_colors[_object_change_color_b] = *change_color;
	placement_data->change_colors[_object_change_color_c] = *change_color;
	placement_data->change_colors[_object_change_color_d] = *change_color;

	return;
}

boolean valid_real_vector2d(
	real_vector2d const *vector)
{
	return valid_real(vector->i) && valid_real(vector->j);
}

static void machine_add_player(
	long machine_index,
	long player_index)
{
	long *machine_player_list;
	long machine_player_index;

	machine_player_list =
		machine_to_player_table[DATUM_INDEX_TO_ABSOLUTE_INDEX(machine_index)];
	for (machine_player_index = 0;
		machine_player_index < MAXIMUM_LOCAL_PLAYERS;
		machine_player_index++)
	{
		if (machine_player_list[machine_player_index] == NONE)
		{
			machine_player_list[machine_player_index] = player_index;
			break;
		}
	}

	if (machine_player_index == MAXIMUM_LOCAL_PLAYERS)
	{
		display_assert(
			"failed to create a player",
			"c:\\halo\\SOURCE\\game\\players.c",
			240,
			TRUE);
		system_exit(-1);
	}

	return;
}

/* port: a player who left the game in progress is no longer its machine's
(its datum stays until the game ends): a machine that joins at the same index
fills the list from its first free entry, and the old players' entries left
it full, or its players taken for the old ones */
void machine_remove_player(
	long player_index)
{
	long machine_index;
	long machine_player_index;

	if (player_index == NONE)
		return;
	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		for (machine_player_index = 0;
			machine_player_index < MAXIMUM_LOCAL_PLAYERS;
			machine_player_index++)
		{
			/* (by its absolute index: a datum's slot is one player's) */
			if (machine_to_player_table[machine_index][machine_player_index] != NONE &&
				DATUM_INDEX_TO_ABSOLUTE_INDEX(machine_to_player_table[machine_index][machine_player_index]) ==
					DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index))
			{
				machine_to_player_table[machine_index][machine_player_index] = NONE;
			}
		}
	}

	return;
}

long player_new(
	long machine_index,
	long player_index,
	short local_player_index,
	struct network_player const *network_player)
{
	struct player_datum *player;
	struct player_datum *player2;
	wchar_t const *player_name;

	if (player_index == NONE)
		player_index = datum_new(player_data);
	else
		player_index = datum_new_at_index(player_data, player_index);

	match_assert("c:\\halo\\SOURCE\\game\\players.c", 309,
		((local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)) || (local_player_index==NONE));

	if (player_index != NONE)
	{
		player = player_get(player_index);
		player_name = L"";
		if (network_player)
			player_name = network_player->name;
		ustrncpy(player->name, player_name, 11);
		player->name[11] = 0;
		player->local_player_index = local_player_index;
		player->unit_index = NONE;
		player->dead_unit_index = NONE;
		player->squad_index = NONE;
		player->cluster_index = NONE;
		player->aim_assist_unit_index = NONE;
		player->teleporter_index = NONE; /* port: single-player teleporters */
		player->speed_multiplier = 1.0f;
		player->team_index = 1;

		player2 = player_get(player_index);
		player2->action_result = _player_action_result_reload;
		player2->action_object_index = NONE;
		player->quit_out_of_game_time = NONE;
		player->quit_out_of_game = FALSE;

		if (network_player)
			csmemcpy(&player->network_player_data, network_player, sizeof(struct network_player));
	}

	machine_add_player(machine_index, player_index);

	return player_index;
}

long find_best_starting_location_index(
	long player_index)
{
	struct scenario *scenario;
	struct encounter_definition *encounter;
	struct player_starting_location *starting_location;
	short starting_location_count;
	short starting_location_index;
	short best_starting_location_index;
	real starting_location_rating;
	real best_starting_location_rating;

	scenario = global_scenario_get();
	starting_location_count = scenario->players.count;
	if (ai_debug.selected_squad_index != NONE)
	{
		encounter = TAG_BLOCK_GET_ELEMENT(
			&scenario->ai_encounters,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index),
			struct encounter_definition);
		if (encounter->player_starting_locations.count > 0)
			starting_location_count = encounter->player_starting_locations.count;
	}

	best_starting_location_index = NONE;
	best_starting_location_rating = 0.0f;
	for (starting_location_index = 0;
		starting_location_index < starting_location_count;
		starting_location_index++)
	{
		starting_location = player_get_starting_location(starting_location_index);
		starting_location_rating = game_engine_get_starting_location_rating(
			player_index,
			starting_location);
		starting_location_rating *= (real)pow(
			(double)real_random_range(0.0f, 1.0f),
			0.5);
		if (starting_location_rating > best_starting_location_rating)
		{
			best_starting_location_rating = starting_location_rating;
			best_starting_location_index = starting_location_index;
		}
	}

	/* port: a multiplayer map played alone (New Game's MULTIPLAYER maps:
	no game engine) has no starting location for no game type, every one
	being for its game types: the player starts at any of them, not at none
	(outside the map, with no pause menu) */
	if (best_starting_location_index == NONE && !game_engine_running() && starting_location_count > 0)
	{
		best_starting_location_index = (short)PIN(
			(short)(real_random_range(0.0f, 1.0f) * starting_location_count), 0, starting_location_count - 1);
	}

	return best_starting_location_index;
}

/* port: paints a network co-op player's unit in their profile colour. The
campaign Spartan is always green because its tag fixes that colour, which
overrides the colour the unit is created with; this replaces fixed colours. */
static void players_coop_color_unit(
	long unit_index,
	real_rgb_color const *color)
{
	struct object_datum *object = object_get(unit_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short index;

	for (index = 0; index < definition->object.change_colors.count && index < NUMBER_OF_OBJECT_CHANGE_COLORS; index++)
	{
		struct object_change_color_definition *change_color = TAG_BLOCK_GET_ELEMENT(
			&definition->object.change_colors, index, struct object_change_color_definition);

		/* skip colours driven by a function, like the shield glow */
		if (change_color->permutations.count > 0 && !change_color->scaled_by && !change_color->darken_by)
		{
			object->object.base_change_colors[index] = *color;
			object->object.outgoing_change_colors[index] = *color;
		}
	}
}

static void player_spawn(
	long player_index)
{
	struct player_datum *player;
	struct game_globals *game_globals;
	struct player_datum *player2;
	struct unit_datum *unit;
	struct scenario *scenario;
	struct game_globals_player_information *player_information;
	struct game_globals_multiplayer_information *multiplayer_information;
	struct player_starting_location const *starting_location;
	struct player_starting_location spawn_location;
	struct object_placement_data placement_data;
	real_rgb_color change_color;
	real_rgb_color change_color_storage;
	long saved_unit_index;
	long weapon_index;
	long unit_definition_index;
	long unit_index;
	long starting_equipment_count;
	short starting_location_index;

	player = player_get(player_index);
	saved_unit_index = NONE;
	if (!game_engine_running() && player->local_player_index != NONE)
	{
		saved_unit_index =
			players_globals->dead_units[player->local_player_index];
		players_globals->dead_units[player->local_player_index] = NONE;
		if (saved_unit_index != NONE)
		{
			unit = unit_get(saved_unit_index);
			if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				object_delete(saved_unit_index);
				saved_unit_index = NONE;
			}
		}
	}

	if (!game_engine_running() && saved_unit_index != NONE)
	{
		unit = unit_get(saved_unit_index);
		weapon_index = unit_inventory_get_weapon(
			saved_unit_index,
			unit->unit.current_weapon_index);
		match_assert(
			"c:\\halo\\SOURCE\\game\\players.c",
			0x73A,
			player->local_player_index!=NONE);
		object_activate(saved_unit_index);
		object_set_visibility(saved_unit_index, TRUE);
		players_set_local_player_unit(
			player->local_player_index,
			saved_unit_index);
		if (weapon_index != NONE)
			object_set_visibility(weapon_index, TRUE);
	}
	else
	{
		scenario = global_scenario_get();
		if (ai_debug.selected_squad_index != NONE)
		{
			TAG_BLOCK_GET_ELEMENT(
				&scenario->ai_encounters,
				DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index),
				struct encounter_definition);
		}

		starting_location_index =
			(short)find_best_starting_location_index(player_index);
		/* port: a network co-op respawn starts behind its teammate
		(players_coop_spawn_location) */
		starting_location = players_coop_spawn_location(&spawn_location);
		if (!starting_location && starting_location_index != NONE)
			starting_location = player_get_starting_location(starting_location_index);
		if (starting_location)
		{
			game_globals = scenario_get_game_globals();
			player_information = TAG_BLOCK_GET_ELEMENT(
				&scenario_get_game_globals()->player_information,
				0,
				struct game_globals_player_information);
			if (player_information->player_unit.index != NONE)
			{
				if (game_engine_running())
				{
					multiplayer_information = TAG_BLOCK_GET_ELEMENT(
						&game_globals->multiplayer_information,
						0,
						struct game_globals_multiplayer_information);
					unit_definition_index = multiplayer_information->unit.index;
				}
				else
				{
					unit_definition_index = player_information->player_unit.index;
				}

				object_placement_data_new(
					&placement_data,
					unit_definition_index,
					NONE);
				placement_data.position = starting_location->position;
				vector3d_from_angle(
					&placement_data.forward,
					starting_location->facing);
				placement_data.up = *global_up3d;
				change_color = *game_engine_player_get_change_color(
					&change_color_storage,
					player_index);
				placement_data_set_change_color(
					&placement_data,
					&change_color);
				unit_index = object_new(&placement_data);
				if (unit_index != NONE && network_coop_active())
					players_coop_color_unit(unit_index, &change_color);
				if (unit_index != NONE)
				{
					unit = unit_try_and_get(unit_index);
					if (unit != NULL)
					{
						player2 = player_get(player_index);
						unit->object.owner_player_index = player_index;
						unit->object.owner_team_index = (short)player2->team_index;
						unit->unit.player_index = player_index;
						player2->unit_index = unit_index;
						unit_set_actively_controlled(unit_index, TRUE);
						if (player2->local_player_index != NONE)
						{
							player_control_new_unit(
								player2->local_player_index,
								unit_index);
						}

						if (!game_engine_running())
						{
							scenario = global_scenario_get();
							starting_equipment_count =
								*(long *)((byte *)scenario + 0x348);
							if (starting_equipment_count > 1 &&
								*(short *)((byte *)player2 + 0xAA) > 0)
							{
								player_add_equipment(
									player2->unit_index,
									1,
									TRUE);
							}
							else if (starting_equipment_count != 0)
							{
								player_add_equipment(
									player2->unit_index,
									0,
									TRUE);
							}
						}
					}
				}
			}
		}
	}

	csmemset(
		player->powerup_durations,
		0,
		sizeof(player->powerup_durations));
	player2 = player_get(player_index);
	player2->action_result = _player_action_result_reload;
	player2->action_object_index = NONE;
	if (!game_engine_running())
		player2->teleporter_index = NONE; /* port: single-player teleporters */
	if (player->local_player_index != NONE)
		observer_obsolete_position(player->local_player_index);

	return;
}

/* the distributed netcode (port/linux/game/network_distributed.c): a
client's player takes the unit the host spawned it with (the host's object,
at the host's index, with the host's weapons), as player_spawn gives a
player the unit it makes */
void network_player_attach_unit(
	long player_index,
	long unit_index)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = unit_get(unit_index);

	/* port: the host's team for the player (auto team balance moves a
	player to the other team at his death: game_engine_player_killed) */
	if (game_engine_has_teams() && unit->object.owner_team_index >= 0 && unit->object.owner_team_index < 2)
		player->team_index = unit->object.owner_team_index;
	unit->object.owner_player_index = player_index;
	unit->object.owner_team_index = (short)player->team_index;
	unit->unit.player_index = player_index;
	player->unit_index = unit_index;
	/* port: Infection's role, which may have come before the unit */
	infection_reconcile_player(player_index);
	unit_set_actively_controlled(unit_index, TRUE);
	if (player->local_player_index != NONE)
		player_control_new_unit(player->local_player_index, unit_index);
	csmemset(player->powerup_durations, 0, sizeof(player->powerup_durations));
	player->action_result = _player_action_result_reload;
	player->action_object_index = NONE;
	if (player->local_player_index != NONE)
		observer_obsolete_position(player->local_player_index);
}

/* ... and shows what the host says its player picked up (the host decides
pickups): the HUD's message, the pickup's sound, a powerup's screen flash */
void network_player_show_pickup(
	long player_index,
	short kind,
	long definition_index,
	short count)
{
	struct player_datum *player = player_get(player_index);
	boolean tag_index_is_group(long tag_index, long group_tag);

	if (player->local_player_index == NONE)
		return;
	switch (kind)
	{
	case _network_pickup_weapon:
		if (tag_index_is_group(definition_index, WEAPON_DEFINITION_TAG))
		{
			hud_picked_up_weapon(player->local_player_index, definition_index);
			if (player->unit_index != NONE)
			{
				player_control_unzoom(player->unit_index);
				network_objects_client_picked_up_weapon(player->local_player_index, player->unit_index,
					definition_index);
			}
		}
		break;
	case _network_pickup_ammunition:
		if (tag_index_is_group(definition_index, WEAPON_DEFINITION_TAG))
		{
			struct weapon_definition *weapon_definition = weapon_definition_get(definition_index);

			hud_picked_up_ammunition(player->local_player_index, definition_index, count);
			if (weapon_definition->weapon.pickup_sound.index != NONE)
				unspatialized_impulse_sound_new(weapon_definition->weapon.pickup_sound.index, 1.0f);
		}
		break;
	case _network_pickup_grenade:
		if (tag_index_is_group(definition_index, EQUIPMENT_DEFINITION_TAG))
		{
			hud_picked_up_grenade(player->local_player_index, definition_index);
			equipment_definition_handle_pickup(definition_index);
		}
		break;
	case _network_pickup_equipment:
		if (tag_index_is_group(definition_index, EQUIPMENT_DEFINITION_TAG))
			hud_picked_up_powerup(player->local_player_index, definition_index);
		break;
	case _network_pickup_powerup:
		if (tag_index_is_group(definition_index, EQUIPMENT_DEFINITION_TAG))
		{
			/* (as player_handle_powerup_equipment shows its player) */
			switch (equipment_definition_get(definition_index)->equipment.powerup_type)
			{
			case _equipment_powerup_overshield: player_over_shield_screen_effect(player_index); break;
			case _equipment_powerup_health: player_health_pack_screen_effect(player_index); break;
			case _equipment_powerup_active_camouflage: player_active_camo_screen_effect(player_index); break;
			}
			hud_picked_up_powerup(player->local_player_index, definition_index);
			equipment_definition_handle_pickup(definition_index);
		}
		break;
	}
}

/* the host: a player on another machine presses the action button with
nothing here to do (to pick up, swap for, enter): what the host has around
them, to the log, at most every few seconds (a client sees what to pick up
where the host has nothing) */
static void network_player_log_idle_action(
	long player_index,
	unsigned long control_flags)
{
	/* (a time past this game's is the last game's: game time restarts) */
	static long logged_times[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	struct player_datum *player = player_get(player_index);
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	struct object_iterator iterator;
	struct unit_datum *unit;
	long nearest_index = NONE;
	real nearest_distance = 0.0f;

	if (game_connection() != _game_connection_network_server ||
		player->local_player_index != NONE || player->action_result != _player_action_result_reload ||
		!(control_flags & (FLAG(_unit_control_action_bit) | FLAG(_unit_control_swap_weapons_bit))) ||
		absolute_index >= HALO_PORT_MAXIMUM_NETWORK_PLAYERS ||
		(logged_times[absolute_index] && logged_times[absolute_index] <= game_time_get() &&
			game_time_get() - logged_times[absolute_index] < 3 * TICKS_PER_SECOND))
	{
		return;
	}
	logged_times[absolute_index] = game_time_get();
	unit = unit_get(player->unit_index);
	object_iterator_new(&iterator, _object_mask_weapon | _object_mask_equipment, 0);
	while (object_iterator_next(&iterator))
	{
		struct object_datum *object = object_get(iterator.index);
		real distance;

		if (object->object.parent_object_index != NONE || !TEST_FLAG(object->object.flags, _object_connected_to_map_bit))
			continue;
		distance = distance3d(&unit->object.position, &object->object.position);
		if (nearest_index == NONE || distance < nearest_distance)
		{
			nearest_index = iterator.index;
			nearest_distance = distance;
		}
	}
	error(2, "distributed: player %ld pressed action with nothing to pick up here: unit %lx at %.2f %.2f %.2f, "
		"nearest item %lx %s at %.2f",
		absolute_index, player->unit_index, unit->object.position.x, unit->object.position.y, unit->object.position.z,
		nearest_index, nearest_index != NONE ? tag_get_name(object_get(nearest_index)->definition_index) : "",
		nearest_distance);
	/* ... and the nearest vehicle: how far its nearest seat's entrance is
	(within 1.0 to get in), and whether the unit moves or the vehicle turns
	too fast (player_examine_nearby_vehicle) */
	{
		struct object_iterator vehicles;
		long vehicle_index = NONE;
		real vehicle_distance = 0.0f;

		object_iterator_new(&vehicles, _object_mask_vehicle, 0);
		while (object_iterator_next(&vehicles))
		{
			real distance = distance3d(&unit->object.position, &object_get(vehicles.index)->object.position);

			if (vehicle_index == NONE || distance < vehicle_distance)
			{
				vehicle_index = vehicles.index;
				vehicle_distance = distance;
			}
		}
		if (vehicle_index != NONE && vehicle_distance < 10.0f)
		{
			struct unit_datum *vehicle = unit_get(vehicle_index);
			short seat_count = unit_definition_get(vehicle->definition_index)->unit.seats.count;
			short seat_index;
			real entrance_distance = REAL_MAX;

			for (seat_index = 0; seat_index < seat_count; seat_index++)
			{
				real_point3d entrance;
				real_point3d seat;

				if (unit_get_seat_entrance_point(player->unit_index, vehicle_index, seat_index, &entrance, &seat, NULL))
				{
					entrance_distance = MIN(entrance_distance,
						MIN(distance3d(&entrance, &unit->object.bounding_sphere_center),
							distance3d(&seat, &unit->object.bounding_sphere_center)));
				}
			}
			error(2, "distributed: ... nearest vehicle %lx %s at %.2f %.2f %.2f (%.2f away), seat entrance %.2f away, "
				"unit speed %.3f, vehicle turning %.3f, up %.2f",
				vehicle_index, tag_get_name(vehicle->definition_index), vehicle->object.position.x,
				vehicle->object.position.y, vehicle->object.position.z, vehicle_distance, entrance_distance,
				magnitude3d(&unit->object.translational_velocity), magnitude3d(&vehicle->object.angular_velocity),
				vehicle->object.up.k);
		}
	}
}

/* ... and gives up the one it has (the host's unit for it is another) */
void network_player_detach_unit(
	long player_index)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = player->unit_index != NONE ?
		(struct unit_datum *)object_try_and_get_and_verify_type(player->unit_index, _object_mask_unit) : NULL;

	if (unit)
	{
		unit->unit.player_index = NONE;
		unit_set_actively_controlled(player->unit_index, FALSE);
	}
	player->unit_index = NONE;
	if (player->local_player_index != NONE)
		player_control_new_unit(player->local_player_index, NONE);
}

/* Exact: January emits this private dead-unit replacement helper from the
   reconstructed player_teleport_internal caller below. */
static void player_pseudo_kill(
	long player_index,
	long replacement_dead_unit_index)
{
	struct player_datum *player;
	struct unit_datum *unit;
	long dead_unit_index;
	long weapon_index;

	player = player_get(player_index);
	if (player->unit_index != NONE)
	{
		if (game_engine_can_score())
		{
			game_statistics_record_kill(
				player->unit_index,
				NONE,
				NONE,
				NONE);
		}

		players_globals->dead_units[player->local_player_index] =
			player->unit_index;
		player_died(player_index);

		dead_unit_index =
			players_globals->dead_units[player->local_player_index];
		unit = unit_get(dead_unit_index);
		weapon_index = unit_inventory_get_weapon(
			dead_unit_index,
			unit_get(dead_unit_index)->unit.current_weapon_index);
		unit->unit.player_index = NONE;
		object_deactivate(dead_unit_index);
		object_set_visibility(dead_unit_index, FALSE);
		if (weapon_index != NONE)
			object_set_visibility(weapon_index, FALSE);

		if (replacement_dead_unit_index != NONE)
			player->dead_unit_index = replacement_dead_unit_index;
		players_globals->all_dead = FALSE;
	}

	return;
}

/* Matching status is tracked in the Players object log; this is the ordinary
   combined-PVS calculation used by the game loop. */
/* Residual instruction scheduling is recorded in the matching log. */
static void players_compute_combined_pvs(
	unsigned long *combined_pvs,
	boolean local_player_only)
{
	struct data_iterator iterator;
	struct player_datum *player;
	struct object_datum *root_object;
	struct structure_bsp *structure_bsp;
	struct structure_leaf *leaf;
	long leaf_index;
	short activating_cluster_index;
	long root_object_index;
	short cluster_index;

	structure_bsp = global_structure_bsp_get();
	csmemset(combined_pvs, 0, 0x40);
	if (!game_in_editor())
	{
		activating_cluster_index = objects_get_activating_cluster_index();
		data_iterator_new(&iterator, player_data);
		while (player = data_iterator_next(&iterator))
		{
			if (local_player_only && player->local_player_index == NONE)
				continue;

			if (player->unit_index != NONE)
			{
				root_object_index =
					object_get_ultimate_parent(player->unit_index);
				root_object = object_get(root_object_index);
				if (root_object->object.location.cluster_index != NONE)
				{
					player->cluster_index =
						root_object->object.location.cluster_index;
				}
			}

			cluster_index = player->cluster_index;
			if (cluster_index != NONE)
			{
				bit_vector_or(
					(short)structure_bsp->clusters.count,
					combined_pvs,
					structure_bsp_get_cluster_pvs(
						structure_bsp,
						cluster_index),
					combined_pvs);
			}
		}

		if (activating_cluster_index != NONE)
		{
			bit_vector_or(
				(short)structure_bsp->clusters.count,
				combined_pvs,
				structure_bsp_get_cluster_pvs(
					structure_bsp,
					activating_cluster_index),
				combined_pvs);
		}
	}
	else
	{
		leaf_index = scenario_leaf_index_from_point(
			&observer_get_camera(0)->position);
		if (leaf_index != NONE)
		{
			leaf = TAG_BLOCK_GET_ELEMENT(
				&global_structure_bsp_get()->leaves,
				scenario_leaf_index_from_point(
					&observer_get_camera(0)->position) & LONG_MAX,
				struct structure_leaf);
			cluster_index = leaf->cluster_index;
			if (cluster_index != NONE)
			{
				bit_vector_or(
					(short)structure_bsp->clusters.count,
					combined_pvs,
					structure_bsp_get_cluster_pvs(
						structure_bsp,
						cluster_index),
					combined_pvs);
			}
		}
	}

	return;
}

static boolean player_handle_action(
	long player_index)
{
	struct player_datum *player;
	struct unit_datum *unit;
	struct unit_datum *nearby_unit;
	struct item_datum *equipment;
	struct players_vehicle_datum *target_vehicle;
	real_matrix4x3 player_matrix;
	real_matrix4x3 target_matrix;
	real_point3d *player_position;
	real_point3d *target_position;
	real_vector3d delta;
	real dot;
	char approach_type;
	boolean result;

	player = player_get(player_index);
	unit_get(player->unit_index);
	result = FALSE;
	switch (player->action_result)
	{
	case _player_action_result_touch_device:
		/* port: on a co-op client the host decides device use; the action is
		relayed to it (network_coop.c) */
		if (!network_coop_devices_remote())
			device_touched(player->action_object_index, player->unit_index);
		result = TRUE;
		break;

	case _player_action_result_swap_for_powerup:
		/* port: a distributed client swaps nothing: the host owns inventories
		and decides pickups, and a remote player's relayed action also reaches
		here */
		if (!players_decide_pickups())
		{
			result = TRUE;
			break;
		}
		unit_drop_current_equipment(player->unit_index);
		if (unit_add_equipment_to_inventory(
			player->unit_index,
			player->action_object_index,
			FALSE))
		{
			equipment = equipment_get(player->action_object_index);
			hud_picked_up_powerup(
				player->local_player_index,
				equipment->definition_index);
			player_network_picked_up(player, player_index, _network_pickup_equipment, equipment->definition_index, 0);
		}
		result = TRUE;
		break;

	case _player_action_result_enter_vehicle:
	case _player_action_result_evict_from_vehicle:
	{
		long nearby_unit_index;
		/* port: MCC biped seats use host-validated interaction. */
		if (mcc_seat_action(player_index, player->action_object_index, player->action_seat_index))
			break;

		if (unit_can_enter_seat(
			player->unit_index,
			player->action_object_index,
			player->action_seat_index,
			(nearby_unit_index = NONE, &nearby_unit_index)))
		{
			unit_enter_seat(
				player->unit_index,
				player->action_object_index,
				player->action_seat_index);
		}
		else if (nearby_unit_index != NONE)
		{
			nearby_unit = unit_get(nearby_unit_index);
			if (nearby_unit->unit.actor_index != NONE)
			{
				ai_try_vehicle_eviction(
					nearby_unit->unit.actor_index,
					player->unit_index,
					TRUE);
			}
		}
		break;
	}

	case _player_action_result_flip_vehicle:
		unit = unit_get(player->unit_index);
		target_vehicle = (struct players_vehicle_datum *)vehicle_get(
			player->action_object_index);
		unit->unit.last_vehicle_index = player->action_object_index;
		unit->unit.game_time_at_last_vehicle_exit = game_time_get();

		if (fabs(target_vehicle->object.forward.k) > 0.70710677f)
		{
			approach_type = (target_vehicle->object.forward.k < 0.f) + 3;
		}
		else
		{
			target_position = &object_get_world_matrix(
				player->action_object_index,
				&target_matrix)->position;
			player_position = &object_get_world_matrix(
				player->unit_index,
				&player_matrix)->position;
			delta.i = target_position->x - player_position->x;
			delta.j = target_position->y - player_position->y;
			delta.k = target_position->z - player_position->z;
			cross_product3d(global_up3d, &delta, &delta);
			dot = dot_product3d(&delta, &target_vehicle->object.forward);
			approach_type = (dot > 0.f) + 1;
		}

		SET_FLAG(target_vehicle->vehicle.flags, _vehicle_upending_bit, TRUE);
		target_vehicle->vehicle.approach_type = approach_type;
		target_vehicle->vehicle.unknown42A = 0;
		result = TRUE;
		break;
	}

	return result;
}

/* Matching status is tracked in the Players object log. */
static boolean player_teleport_internal(
	long player_index,
	long source_unit_index,
	real_point3d const *position)
{
	struct player_datum *player = player_get(player_index);
	long player_unit_index = player->unit_index;
	struct biped_datum *biped = biped_get(player_unit_index);
	boolean result = FALSE;
	/* port: where the unit was, for a network co-op teleport that would leave
	it on a loading zone (below) */
	real_point3d original_position = biped->object.position;

	match_assert(
		"c:\\halo\\SOURCE\\game\\players.c",
		0x4FB,
		source_unit_index==NONE || local_player_count()>1 || game_connection()!=_game_connection_local);
	if (source_unit_index != NONE &&
		object_get_ultimate_parent(source_unit_index) != source_unit_index)
	{
		long source_root_object_index = object_get_ultimate_parent(source_unit_index);
		struct object_datum *source_root_object;
		real_vector3d best_adjustment_vector;
		real collision_radius;
		real_matrix4x3 adjustment_matrix;
		real scale;
		short adjustment_index;
		real_point3d anchor_point;

		unit_get(source_unit_index);
		source_root_object = object_get(source_root_object_index);
		best_adjustment_vector = source_root_object->object.translational_velocity;
		best_adjustment_vector.k = 0.f;
		source_unit_index = source_root_object_index;
		if (!(magnitude_squared3d(&best_adjustment_vector) > 0.f))
		{
			if (source_root_object->object.forward.k < 0.70710677f)
			{
				best_adjustment_vector = source_root_object->object.forward;
			}
			else
			{
				best_adjustment_vector = source_root_object->object.up;
			}
		}
		best_adjustment_vector.k = 0.f;

		collision_radius = biped_definition_get(biped->definition_index)->biped.collision_radius;
		scale = collision_radius * 3.f + source_root_object->object.bounding_sphere_radius;
		match_assert(
			"c:\\halo\\SOURCE\\game\\players.c",
			0x525,
			magnitude3d(&best_adjustment_vector));
		match_assert(
			"c:\\halo\\SOURCE\\game\\players.c",
			0x526,
			scale);

		negate_vector3d(
			&best_adjustment_vector,
			&best_adjustment_vector);
		normalize3d(&best_adjustment_vector);
		matrix4x3_from_point_and_vectors(
			&adjustment_matrix,
			&source_root_object->object.bounding_sphere_center,
			&best_adjustment_vector,
			global_up3d);
		adjustment_matrix.scale = scale;

		for (adjustment_index = 0;
			adjustment_index < NUMBEROF(adjustment_weights) && !result;
			adjustment_index++)
		{
			matrix4x3_transform_point(
				&adjustment_matrix,
				&adjustment_weights[adjustment_index],
				&anchor_point);
			result = biped_fix_position(
				player_unit_index,
				source_unit_index,
				&anchor_point,
				NULL,
				2.f,
				FALSE,
				FALSE,
				TRUE);

			if (!result)
			{
				short random_adjustment_index;
				real_point3d new_position;
				real_vector3d random_offset;

				for (random_adjustment_index = 0;
					random_adjustment_index < 8 && !result;
					random_adjustment_index++)
				{
					random_offset = *global_zero_vector3d;
					random_direction3d(&random_offset);
					point_from_line3d(
						&anchor_point,
						&random_offset,
						collision_radius,
						&new_position);
					result = biped_fix_position(
						player_unit_index,
						source_unit_index,
						&new_position,
						NULL,
						2.f,
						FALSE,
						FALSE,
						TRUE);
				}
			}
		}
	}
	else
	{
		result = biped_fix_position(
			player_unit_index,
			source_unit_index,
			(real_point3d *)position,
			NULL,
			2.f,
			FALSE,
			FALSE,
			TRUE);
	}

	player->cluster_index = NONE;
	if (result)
	{
		struct scenario *scenario = global_scenario_get();
		short bsp_switch_trigger_volume_index;

		match_assert(
			"c:\\halo\\SOURCE\\game\\players.c",
			0x56A,
			player->unit_index!=NONE);
		for (bsp_switch_trigger_volume_index = 0;
			bsp_switch_trigger_volume_index < scenario->bsp_switch_trigger_volumes.count;
			bsp_switch_trigger_volume_index++)
		{
			struct scenario_bsp_switch_trigger_volume *bsp_switch_trigger_volume = TAG_BLOCK_GET_ELEMENT(
				&scenario->bsp_switch_trigger_volumes,
				bsp_switch_trigger_volume_index,
				struct scenario_bsp_switch_trigger_volume);

			if (bsp_switch_trigger_volume->source_structure_bsp_index ==
				global_structure_bsp_index &&
				scenario_trigger_volume_test_object(
					bsp_switch_trigger_volume->trigger_volume_index,
					player->unit_index))
			{
				result = FALSE;
				/* port: the Xbox game killed the player there; network co-op
				leaves them where they were instead, not on the zone, where they
				would switch the BSP straight back (a dedicated server's team
				was pulled back and forth so) */
				if (network_coop_active())
					object_set_position(player_unit_index, &original_position, NULL, NULL);
				break;
			}
		}
	}

	if (result)
	{
		biped->object.translational_velocity = *global_zero_vector3d;
		if (source_unit_index != NONE)
		{
			real_vector3d forward = unit_get(source_unit_index)->object.forward;
			struct biped_datum *source_biped = biped_try_and_get(source_unit_index);

			if (source_biped && source_biped->biped.elevator_object_index != NONE)
			{
				biped->biped.elevator_object_index =
					source_biped->biped.elevator_object_index;
				biped->biped.elevator_ticks = source_biped->biped.elevator_ticks;
			}

			biped->unit.desired_facing_vector = forward;
			biped->unit.desired_aiming_vector = forward;
			biped->unit.desired_looking_vector = forward;
			if (player->local_player_index != NONE)
			{
				player_control_set_facing(
					player->local_player_index,
					&forward);
			}
		}

		if (source_unit_index != NONE)
		{
			long respawn_effect_index = TAG_BLOCK_GET_ELEMENT(
				&scenario_get_game_globals()->player_information,
				0,
				struct game_globals_player_information)->coop_respawn_effect.index;

			if (respawn_effect_index != NONE)
			{
				players_compute_combined_pvs(players_globals->combined_pvs, FALSE);
				effect_new_from_object(
					respawn_effect_index,
					player_unit_index,
					player_unit_index,
					NONE,
					0.f,
					0.f,
					NULL,
					NULL);
			}
		}
	}
	else
	{
		error(2, "couldn't teleport player into a valid location");
		/* port: only a local player is pseudo-killed, because the respawn
		hands the unit back to a local player; another machine's stays put
		(the Xbox halted for it). Network co-op respawns its own way, so its
		players stay put too. */
		if (player->local_player_index != NONE && !network_coop_active())
			player_pseudo_kill(player_index, source_unit_index);
	}

	return result;
}

boolean player_teleport(
	long player_index,
	long source_unit_index,
	real_point3d const *position)
{
	struct player_datum *player;
	struct biped_datum *biped;
	long unit_index;
	boolean result;

	player = player_get(player_index);
	unit_index = player->unit_index;
	biped = biped_try_and_get(unit_index);
	result = FALSE;
	if (biped)
	{
		if (biped->object.parent_object_index != NONE)
			unit_exit_seat_end(unit_index);
		result = player_teleport_internal(player_index, source_unit_index, position);
	}

	return result;
}

void players_debug_render(
	void)
{
	struct collision_result collision;
	real_point3d pill_position;
	real_vector3d pill_vector;
	real initial_radius;
	real_point3d fixed_position;
	short local_player_count;
	real pill_height;
	real pill_width;
	short local_player_index;
	long player_index;
	long biped_index;
	struct player_datum *player;
	struct unit_datum *unit;
	struct biped_definition *biped_definition;

	if (debug_render_player_teleport)
	{
		for (local_player_count = 0, local_player_index = local_player_get_next(NONE);
			local_player_count < 2 && local_player_index != NONE;
			local_player_count++, local_player_index = local_player_get_next(local_player_index))
		{
			match_assert("c:\\halo\\SOURCE\\game\\players.c", 0x3AF,
				local_player_index>=NONE && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

			if (players_globals->local_players[local_player_index] != NONE)
			{
				player_index = local_player_get_player_index(local_player_index);
				player = player_get(player_index);
				biped_index = player->unit_index;
				if (biped_index != NONE)
				{
					unit = unit_get(biped_index);
					biped_get_physics_pill(
						biped_index,
						&fixed_position,
						&initial_radius,
						&initial_radius);
					if (biped_fix_position(
						NONE,
						biped_index,
						&fixed_position,
						&fixed_position,
						2.0f,
						FALSE,
						TRUE,
						TRUE))
					{
						biped_definition = biped_definition_get(unit->definition_index);
						biped_get_physics_pill(
							biped_index,
							&pill_position,
							&pill_height,
							&pill_width);
						fixed_position.z +=
							biped_definition->biped.collision_radius;
						scale_vector3d(global_up3d, pill_height, &pill_vector);
						if (collision_test_pill(
							_collision_test_for_player_teleport_flags,
							&fixed_position,
							&pill_vector,
							pill_width,
							biped_index,
							&collision))
						{
							render_debug_pill(
								FALSE,
								&fixed_position,
								&pill_vector,
								pill_width,
								global_real_argb_red);
						}
						else
						{
							render_debug_pill(
								FALSE,
								&fixed_position,
								&pill_vector,
								pill_width,
								global_real_argb_green);
						}
					}
				}
			}
		}
	}

	return;
}

static void player_update_powerups(
	long player_index)
{
	struct player_datum *player;
	short powerup_index;

	player = player_get(player_index);
	for (powerup_index= 0; powerup_index<NUMBER_OF_PLAYER_POWERUPS; powerup_index++)
	{
		if (player->powerup_durations[powerup_index] > 0)
		{
			player->powerup_durations[powerup_index]--;
			if (player->powerup_durations[powerup_index] == 0)
				player_powerup_off(player_index, powerup_index);
		}
	}

	return;
}

void debug_player_teleport(
	short local_player_index,
	short target_local_player_index)
{
	long player_index;
	long unit_index;
	long target_player_index;
	long target_unit_index;
	struct player_datum *player;
	struct unit_datum *target_unit;

	player_index = local_player_get_player_index(local_player_index);
	if (player_index == NONE)
	{
		unit_index = NONE;
	}
	else
	{
		player = player_get(local_player_get_player_index(local_player_index));
		unit_index = player->unit_index;
	}

	target_player_index = local_player_get_player_index(target_local_player_index);
	if (target_player_index == NONE)
	{
		target_unit_index = NONE;
	}
	else
	{
		player = player_get(local_player_get_player_index(target_local_player_index));
		target_unit_index = player->unit_index;
	}

	if (unit_index != NONE && target_unit_index != NONE)
	{
		target_unit = unit_get(target_unit_index);
		player_teleport_internal(
			player_index_from_unit_index(unit_index),
			target_unit_index,
			&target_unit->object.bounding_sphere_center);
	}

	return;
}

boolean players_respawn_coop(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	struct biped_datum *biped;
	struct players_vehicle_datum *vehicle;
	long respawn_unit_index;
	long root_object_index;
	boolean result;
	boolean dangerous;

	/* port: network co-op checks safety around each teammate instead
	(players_respawn_network_coop) */
	if (game_connection() == _game_connection_network_server && network_coop_active())
		return players_respawn_network_coop(FALSE);

	players_globals->respawn_failure = 0;
	result = FALSE;
	if (!players_globals->respawn_failed)
	{
		if (dangerous_projectiles_near_player() ||
			any_unit_is_dangerous())
		{
			players_globals->respawn_failure = 1;
			goto result_complete;
		}
	}

	if (!players_globals->respawn_failed &&
		ai_enemies_attacking_player())
	{
		players_globals->respawn_failure = 2;
		goto result_complete;
	}

	respawn_unit_index = NONE;
	data_iterator_new(&iterator, player_data);
	while (player = data_iterator_next(&iterator))
	{
		if (player->unit_index != NONE)
		{
			root_object_index =
				object_get_ultimate_parent(player->unit_index);
			if (root_object_index == player->unit_index)
			{
				biped = biped_try_and_get(player->unit_index);
				if (biped)
				{
					dangerous = TEST_FLAG(
						biped->biped.flags,
						_biped_airborne_bit);
				}
				else
				{
					dangerous = FALSE;
				}
			}
			else
			{
				vehicle =
					(struct players_vehicle_datum *)
						object_try_and_get_and_verify_type(
							root_object_index,
							_object_mask_vehicle);
				if (vehicle)
					dangerous = vehicle->vehicle.unknown_state > 0;
				else
					dangerous = FALSE;
			}

			if (!dangerous)
				respawn_unit_index = player->unit_index;
			else
				players_globals->respawn_failure = 3;
		}
	}

	if (respawn_unit_index != NONE)
	{
		result = TRUE;
		data_iterator_new(&iterator, player_data);
		while (player = data_iterator_next(&iterator))
		{
			if (player->unit_index == NONE)
			{
				player_spawn(iterator.datum_index);
				if (player->unit_index != NONE)
				{
					result = player_teleport(
						iterator.datum_index,
						respawn_unit_index,
						&object_get(respawn_unit_index)->
							object.bounding_sphere_center);
				}
				else
				{
					result = FALSE;
				}
			}
		}
	}

	players_globals->respawn_failed =
		players_globals->respawn_failed && !result;
	if (result)
		players_globals->respawn_failure = 0;

result_complete:
	return result;
}

/* ---------- port: network co-op

A network game on a campaign map with no game engine is co-op. Players
spawn on the host and respawn beside each other, as in local co-op
(players_respawn_coop). When everyone is dead, the host's team-wipe policy
chooses a checkpoint revert or position-only respawn. The latter uses
positions main_save_map_private recorded, or the map's start if that was
on another BSP. A changed roster or missing checkpoint also uses this
position-only path. */

static boolean players_coop_room_to_spawn(
	void);
static long player_spawnable_beside(
	struct player_datum const *player);
static boolean player_place_beside_teammate(
	long player_index);
static long players_coop_respawn_unit(
	void);
static boolean players_coop_respawn_beside(
	long player_index,
	long anchor_unit_index);

/* How long into a level the extra players wait before spawning. The opening
cutscene starts a tick or so in, and the first player may still be somewhere
with no room beside them (the drop pod on Halo). */
#define COOP_LEVEL_START_TICKS (2 * TICKS_PER_SECOND)

/* Co-op: TRUE while players after the first are held back from spawning:
during the level's first seconds, during a cutscene, or until a teammate has
been free on foot for a while (players_coop_room_to_spawn). */
static boolean players_coop_extras_held(
	void)
{
	return game_time_get() < COOP_LEVEL_START_TICKS || cinematic_in_progress() || !players_coop_room_to_spawn();
}

/* Co-op host: TRUE if a player who hasn't spawned on this level yet may
spawn now. The first player spawns at once (the level's script places them).
The others spawn beside a teammate (player_place_beside_teammate) once nothing
holds them back (players_coop_extras_held): when the opening cutscene ends or
is skipped, or straight away if they join later. */
static boolean players_coop_may_spawn(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index != NONE)
			return !players_coop_extras_held();
	}

	return TRUE;
}

/* TRUE if this player hasn't spawned on the level yet and is being held
back (players_coop_extras_held); they spectate a teammate meanwhile */
boolean players_coop_waiting_to_start(
	long player_index)
{
	struct player_datum *player = player_try_and_get(player_index);

	return player && player->unit_index == NONE && player->statistics.deaths == 0 && network_coop_active() &&
		players_coop_extras_held();
}

/* an enemy projectile this close (world units) makes a teammate unsafe
to respawn beside */
#define COOP_RESPAWN_DANGER_RADIUS 15.0f
/* how often the respawn's safety test runs while someone is dead */
#define COOP_RESPAWN_CHECK_TICKS (TICKS_PER_SECOND / 2)
/* after waiting this long for a safe teammate, the dead respawn beside any
teammate standing on the ground. A large game waits this long for someone
safe inside the largest group, then uses that group anyway */
#define COOP_RESPAWN_FALLBACK_TICKS (10 * TICKS_PER_SECOND)
/* this many players in a campaign game is massive co-op. Respawns go to the
largest group, and a dead host uses that same choice */
#define COOP_MAJORITY_PLAYERS 5
/* teammates within this distance (world units) count as one group */
#define COOP_MAJORITY_RADIUS 30.0f

/* TRUE if an enemy projectile (a grenade, a plasma bolt) is flying near the
unit. Players' own shots and needles stuck in a body don't count. */
static boolean players_coop_danger_near(
	long unit_index)
{
	real_point3d const *center = &object_get(unit_index)->object.bounding_sphere_center;
	real radius_squared = COOP_RESPAWN_DANGER_RADIUS * COOP_RESPAWN_DANGER_RADIUS;
	struct object_iterator iterator;
	struct object_datum *object;

	object_iterator_new(&iterator, _object_mask_projectile, 0);
	while ((object = object_iterator_next(&iterator)) != NULL)
	{
		if (object->object.owner_player_index == NONE && object->object.parent_object_index == NONE &&
			distance_squared3d(center, &object->object.bounding_sphere_center) <= radius_squared)
		{
			return TRUE;
		}
	}

	return FALSE;
}

/* TRUE if the unit (or the vehicle it rides) is inside the loaded structure
BSP. In network co-op players can be left outside it after a BSP switch.
(An object moved outside the map keeps the location it had, a cluster of the
BSP it left: only its flag says it is outside, object_reconnect_to_map.) */
static boolean players_coop_unit_in_structure(
	long unit_index)
{
	struct object_datum *root = object_get(object_get_ultimate_parent(unit_index));

	return root->object.location.cluster_index != NONE && !TEST_FLAG(root->object.flags, _object_outside_of_map_bit);
}

/* TRUE if a living player's unit is on solid ground: inside the structure
BSP, not airborne and not in a moving vehicle */
static boolean players_coop_unit_grounded(
	long unit_index)
{
	long root_index = object_get_ultimate_parent(unit_index);

	if (!players_coop_unit_in_structure(unit_index))
		return FALSE;
	if (root_index == unit_index)
	{
		struct biped_datum *biped = biped_try_and_get(unit_index);

		return !biped || !TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
	}
	else
	{
		struct players_vehicle_datum *vehicle = (struct players_vehicle_datum *)
			object_try_and_get_and_verify_type(root_index, _object_mask_vehicle);

		return !vehicle || vehicle->vehicle.unknown_state <= 0;
	}
}

/* TRUE if it is safe to respawn beside a living player's unit: grounded,
not under attack, and no enemy projectile nearby */
static boolean players_coop_unit_safe(
	long unit_index)
{
	return players_coop_unit_grounded(unit_index) && !ai_port_enemies_attacking_unit(unit_index) &&
		!players_coop_danger_near(unit_index);
}

/* the unit of a living player that passes `test`, the host's first (the
team follows the host: its players are the host machine's local ones), or
NONE. A game of COOP_MAJORITY_PLAYERS or more respawns with
players_coop_respawn_unit instead. */
static long players_coop_unit_where(
	boolean (*test)(long unit_index))
{
	struct data_iterator iterator;
	struct player_datum *player;
	long found_index = NONE;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index == NONE || !test(player->unit_index))
			continue;
		if (player->local_player_index != NONE)
			return player->unit_index;
		if (found_index == NONE)
			found_index = player->unit_index;
	}

	return found_index;
}

/* how many players are in this campaign game, not counting someone who quit */
static short players_coop_session_count(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	short count = 0;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (!player->quit_out_of_game)
			count++;
	}

	return count;
}

/* TRUE when respawns use the largest group */
static boolean players_coop_use_majority(
	void)
{
	return players_coop_session_count() >= COOP_MAJORITY_PLAYERS;
}

/* TRUE when a player can be stood beside: on foot, or in a vehicle a player
drives. An AI vehicle (Silent Cartographer's Pelican) is not */
static boolean players_coop_unit_spawnable(
	long unit_index)
{
	long player_index = unit_get(unit_index)->unit.player_index;

	return player_index != NONE && player_spawnable_beside(player_get(player_index)) != NONE;
}

/* how many listed positions are within radius of the one at index, including
itself */
static short players_coop_near_count(
	real_point3d const *positions,
	short count,
	short index,
	real radius_squared)
{
	short other_index;
	short near_count = 0;

	for (other_index = 0; other_index < count; other_index++)
	{
		if (distance_squared3d(&positions[index], &positions[other_index]) <= radius_squared)
			near_count++;
	}

	return near_count;
}

/* who a network co-op respawn is placed beside. Fewer than
COOP_MAJORITY_PLAYERS uses the host's teammate (players_coop_unit_where):
a safe one, or after COOP_RESPAWN_FALLBACK_TICKS one on the ground. A larger
game uses the largest group of living teammates, jumping, riding, or
standing where the BSP has no cluster (a beach) included. The respawn is
beside someone in that group who is safe to spawn next to. When that whole
group is in a fight, it waits out COOP_RESPAWN_FALLBACK_TICKS and then uses
someone standing in the BSP anyway, in the group if it has one. A safe
player outside the group does not win. A dead host has no unit, so the same
count applies to them. NONE while the group is still unsafe, or while
nobody alive is standing in the BSP. */
static long players_coop_respawn_unit(
	void)
{
	long unit_indices[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	real_point3d positions[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	struct data_iterator iterator;
	struct player_datum *player;
	real radius_squared = COOP_MAJORITY_RADIUS * COOP_MAJORITY_RADIUS;
	short count = 0;
	short anchor_index = 0;
	short anchor_count = 0;
	short safe_index = -1;
	short safe_count = 0;
	short index;

	if (!players_coop_use_majority())
	{
		long host_index = players_coop_unit_where(players_coop_unit_safe);

		if (host_index == NONE &&
			game_time_get() + 1 - players_coop_state.respawn_wait_since >= COOP_RESPAWN_FALLBACK_TICKS)
		{
			host_index = players_coop_unit_where(players_coop_unit_grounded);
		}
		return host_index;
	}

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL && count < NETWORK_GAME_MAXIMUM_PLAYER_COUNT)
	{
		/* every living teammate, not only one the BSP calls grounded: a
		fight is people jumping, riding, or standing where the cluster is
		none, and leaving them out made a lone safe player the whole group
		or left nobody to fall back on */
		if (player->unit_index == NONE)
			continue;
		unit_indices[count] = player->unit_index;
		positions[count] = object_get(player->unit_index)->object.bounding_sphere_center;
		count++;
	}
	if (count == 0)
		return NONE;
	for (index = 0; index < count; index++)
	{
		short near_count = players_coop_near_count(positions, count, index, radius_squared);

		if (near_count > anchor_count)
		{
			anchor_count = near_count;
			anchor_index = index;
		}
	}
	for (index = 0; index < count; index++)
	{
		short near_count;

		if (distance_squared3d(&positions[anchor_index], &positions[index]) > radius_squared ||
			!players_coop_unit_safe(unit_indices[index]) ||
			!players_coop_unit_spawnable(unit_indices[index]))
		{
			continue;
		}
		near_count = players_coop_near_count(positions, count, index, radius_squared);
		if (near_count > safe_count)
		{
			safe_count = near_count;
			safe_index = index;
		}
	}
	if (safe_index >= 0)
		return unit_indices[safe_index];
	if (game_time_get() + 1 - players_coop_state.respawn_wait_since >= COOP_RESPAWN_FALLBACK_TICKS)
	{
		short fallback_index = -1;
		short fallback_count = 0;
		boolean fallback_in_group = FALSE;

		/* someone standing in the BSP, even under fire: in the group if it
		has one, else anyone. Never someone in the air, outside the BSP or
		riding an AI vehicle (the Pelican): NONE waits for one */
		for (index = 0; index < count; index++)
		{
			short near_count;
			boolean in_group;

			if (!players_coop_unit_grounded(unit_indices[index]) ||
				!players_coop_unit_spawnable(unit_indices[index]))
			{
				continue;
			}
			in_group = distance_squared3d(&positions[anchor_index], &positions[index]) <= radius_squared;
			if (fallback_in_group && !in_group)
				continue;
			near_count = players_coop_near_count(positions, count, index, radius_squared);
			if ((in_group && !fallback_in_group) || near_count > fallback_count)
			{
				fallback_count = near_count;
				fallback_index = index;
				fallback_in_group = in_group;
			}
		}
		return fallback_index >= 0 ? unit_indices[fallback_index] : NONE;
	}

	return NONE;
}

/* the teammate a network co-op respawn is for, while player_spawn makes
the player (players_respawn_network_coop), else NONE */
static long players_coop_spawn_beside_index = NONE;

/* how far behind the teammate a respawn starts (world units) past what it
rides (its bounding sphere) */
#define COOP_SPAWN_BEHIND_DISTANCE 0.5f

/* port: where player_spawn makes a network co-op respawn: behind the
teammate it is for, facing their way, in the loaded structure BSP (or on the
teammate, where behind them is outside it). Spawned at the level's start, a
player whose teleport beside the teammate found no room (one riding a
vehicle) was left there, outside the BSP, for the stranded rescue to take
to the last checkpoint. NULL when no respawn is being made. */
static struct player_starting_location const *players_coop_spawn_location(
	struct player_starting_location *location)
{
	struct object_datum *beside;

	if (players_coop_spawn_beside_index == NONE)
		return NULL;
	beside = object_get(object_get_ultimate_parent(players_coop_spawn_beside_index));
	csmemset(location, 0, sizeof(*location));
	point_from_line3d(&beside->object.position, &beside->object.forward,
		-(beside->object.bounding_sphere_radius + COOP_SPAWN_BEHIND_DISTANCE), &location->position);
	/* (in front of them where behind is on a loading zone, which would switch
	the BSP back: player_position_switches_bsp) */
	if (player_position_switches_bsp(&location->position))
	{
		point_from_line3d(&beside->object.position, &beside->object.forward,
			beside->object.bounding_sphere_radius + COOP_SPAWN_BEHIND_DISTANCE, &location->position);
	}
	if (scenario_leaf_index_from_point(&location->position) == NONE ||
		player_position_switches_bsp(&location->position))
	{
		location->position = beside->object.position;
	}
	location->facing = arctangent(beside->object.forward.j, beside->object.forward.i);

	return location;
}

/* Network co-op respawn: the dead come back beside the first safe teammate,
the host's before the others, or after COOP_RESPAWN_FALLBACK_TICKS beside
one at least on the ground, so a long fight can't keep them out. With
COOP_MAJORITY_PLAYERS or more they come back beside the largest group, and
a dead host does too. The campaign's own test (players_respawn_coop) is
map-wide (any projectile or enemy attack anywhere), which with many players
spread out would almost never pass. Returns whether everyone waiting came
back. */
static boolean players_respawn_network_coop(
	boolean first_spawn)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long safe_unit_index;
	boolean result = TRUE;

	if (!players_coop_state.respawn_wait_since)
		players_coop_state.respawn_wait_since = game_time_get() + 1;
	/* main.c calls this every tick while someone is dead; the safety test
	walks all the map's projectiles, so twice a second is enough */
	if (game_time_get() % COOP_RESPAWN_CHECK_TICKS != 0)
		return FALSE;
	safe_unit_index = players_coop_respawn_unit();
	if (safe_unit_index == NONE)
		return FALSE;
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		/* a first spawn is someone who has not died yet, past the opening.
		a death is everyone else, and not someone still held for that opening */
		if (player->unit_index != NONE || player->quit_out_of_game)
			continue;
		if (first_spawn)
		{
			if (player->statistics.deaths != 0 || cinematic_in_progress() ||
				game_time_get() < COOP_LEVEL_START_TICKS)
			{
				continue;
			}
		}
		else if (players_coop_waiting_to_start(iterator.datum_index))
		{
			continue;
		}
		players_coop_spawn_beside_index = safe_unit_index;
		player_spawn(iterator.datum_index);
		players_coop_spawn_beside_index = NONE;
		if (player->unit_index == NONE)
			result = FALSE;
		/* (beside that teammate, else somewhere in their group; with no
		room, left behind them, where player_spawn put them) */
		else if (!players_coop_respawn_beside(iterator.datum_index, safe_unit_index))
			result = FALSE;
	}
	if (result)
		players_coop_state.respawn_wait_since = 0;

	return result;
}

/* What a new player can spawn beside: the player's unit on foot, or the
vehicle it rides if a player drives it (a Warthog). NONE while scripts hold
the controls (Pillar of Autumn's cryo tube) or while it rides an AI vehicle
(Silent Cartographer's Pelican), which would put the new player inside. */
static long player_spawnable_beside(
	struct player_datum const *player)
{
	long vehicle_index;
	long driver_index;

	if (player->unit_index == NONE || !player_input_enabled() || !players_coop_unit_in_structure(player->unit_index))
		return NONE;
	vehicle_index = object_get_ultimate_parent(player->unit_index);
	if (vehicle_index == player->unit_index)
		return vehicle_index;
	driver_index = object_try_and_get_and_verify_type(vehicle_index, _object_mask_unit) ?
		unit_get(vehicle_index)->unit.driver_object_index : NONE;
	return driver_index != NONE && unit_get(driver_index)->unit.player_index != NONE ? vehicle_index : NONE;
}

/* How long a teammate must have been somewhere spawnable before others
spawn beside them, so nobody lands inside a vehicle they just left. */
#define COOP_DISEMBARK_TICKS (4 * TICKS_PER_SECOND)

/* Where the player comes back: their position at the last checkpoint, or,
when that was on another structure BSP (everyone died before the next one),
where they last stood on the ground on this one. NULL if the player has
neither (they joined since); they come back beside a teammate. */
static real_point3d const *players_checkpoint_position(
	long player_index)
{
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	if (players_checkpoint.valid && players_checkpoint.structure_bsp_index == global_structure_bsp_index_get())
		return players_checkpoint.has_position[index] ? &players_checkpoint.positions[index] : NULL;
	if (players_coop_state.ground_structure_bsp_index == global_structure_bsp_index_get() &&
		players_coop_state.has_ground_position[index])
	{
		return &players_coop_state.ground_positions[index];
	}

	return NULL;
}

/* TRUE if a biped stands on something (not airborne), in the BSP or not */
static boolean players_coop_unit_grounded_anywhere(
	long unit_index)
{
	struct biped_datum *biped = biped_try_and_get(unit_index);

	return biped && !TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
}

/* TRUE if the unit is outside the loaded structure BSP, where it would fall
forever: on foot, or in a vehicle that is empty or player-driven. AI-driven
vehicles are ignored because the intro Pelicans fly outside the BSP. */
static boolean players_coop_unit_stranded(
	long unit_index,
	boolean switched)
{
	long vehicle_index = object_get_ultimate_parent(unit_index);
	long driver_index;

	if (players_coop_unit_in_structure(unit_index))
		return FALSE;
	/* (on foot: only while falling, not standing on something the BSP
	doesn't hold, such as an elevator in its shaft. Just after a switch,
	whatever it stands on: a player left standing still where the old BSP's
	floor was is at rest, and hangs in the void without falling) */
	if (vehicle_index == unit_index)
		return switched || !players_coop_unit_grounded_anywhere(unit_index);
	driver_index = object_try_and_get_and_verify_type(vehicle_index, _object_mask_unit) ?
		unit_get(vehicle_index)->unit.driver_object_index : NONE;
	return driver_index == NONE || unit_get(driver_index)->unit.player_index != NONE;
}

/* How long a player can be falling outside the BSP before being brought
back. A BSP switch settles in a tick or two; waiting longer avoids moving
someone who is only crossing a seam or riding over a gap. */
#define COOP_STRANDED_TICKS (2 * TICKS_PER_SECOND)

/* After a BSP switch, how long the co-op host lets no other trigger switch
it while the players are brought into the new one, and the longest it then
waits for every machine to have loaded it */
#define COOP_BSP_SWITCH_SETTLE_TICKS (2 * TICKS_PER_SECOND)
#define COOP_BSP_SWITCH_WAIT_TICKS (10 * TICKS_PER_SECOND)

/* how often a client's player standing on a loading zone is reminded that
the host's crossing switches the BSP */
#define COOP_HOST_WAIT_MESSAGE_TICKS (3 * TICKS_PER_SECOND)

/* Co-op host, each tick: a player stranded for COOP_STRANDED_TICKS is moved
beside a grounded teammate inside the BSP, else any teammate inside it, else
to the last checkpoint. Skipped while scripts hold the controls, since
cutscenes place the players themselves. A loading zone's switch already
moves everyone (players_reconnect_to_structure_bsp); this catches anyone it
missed. A script's switch_bsp moves no one: a campaign switches for whoever
stands in a volume ((volume_test_objects <volume> (players))), and anyone
elsewhere is left outside the new BSP, falling through the floor or hanging
in the void, with nothing drawn round them. So for
COOP_BSP_SWITCH_SETTLE_TICKS after a switch, a player stranded is moved
beside a teammate in the new BSP at once (called in the switch's tick too:
players_update_after_game). */
static void players_coop_rescue_stranded(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long since_switch = game_time_get() - players_coop_state.bsp_switch_time;
	/* (a revert can take the game's time back before the last switch) */
	boolean switched = since_switch >= 0 && since_switch < COOP_BSP_SWITCH_SETTLE_TICKS;

	if (!network_coop_active() || game_connection() != _game_connection_network_server)
		return;
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		long *since = &players_coop_state.stranded_since[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index)];
		long teammate_index;
		boolean rescued;
		/* (at once only for a first try: one that failed waits, below) */
		boolean at_once = switched && *since == 0;

		if (player->unit_index == NONE || !player_input_enabled() ||
			!players_coop_unit_stranded(player->unit_index, switched))
		{
			*since = 0;
			continue;
		}
		if (*since == 0)
			*since = game_time_get() + 1;
		if (!at_once && game_time_get() + 1 - *since < COOP_STRANDED_TICKS)
			continue;
		teammate_index = players_coop_unit_where(players_coop_unit_grounded);
		if (teammate_index == NONE)
			teammate_index = players_coop_unit_where(players_coop_unit_in_structure);
		if (teammate_index != NONE)
		{
			rescued = player_teleport(iterator.datum_index, teammate_index,
				&object_get(teammate_index)->object.bounding_sphere_center);
		}
		else if (at_once)
		{
			/* (nobody is in the new BSP yet, as when the scripts are still
			placing everyone: tried again next tick, and after the switch's
			settling, the wait as before) */
			*since = 0;
			continue;
		}
		else
		{
			real_point3d const *position = players_checkpoint_position(iterator.datum_index);

			rescued = position && player_teleport(iterator.datum_index, NONE, position);
		}
		if (rescued)
		{
			error(_error_silent, "co-op: player %ld was outside structure bsp #%d for %ld ticks: moved %s",
				(long)DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index), (int)global_structure_bsp_index,
				game_time_get() + 1 - *since, teammate_index != NONE ? "beside a teammate" : "to the last checkpoint");
		}
		/* (port: and one that found no spot waits as long again before the
		next try, rather than being moved about every tick) */
		*since = rescued ? 0 : game_time_get() + 1;
	}
}

/* port: the unit of the host's first player in the level (on the host, its
local players), or NONE */
static long players_coop_host_unit(
	void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_LOCAL_PLAYERS; local_player_index++)
	{
		long player_index = local_player_get_player_index(local_player_index);
		long unit_index = player_index != NONE ? player_get(player_index)->unit_index : NONE;

		if (unit_index != NONE && players_coop_unit_in_structure(unit_index))
			return unit_index;
	}

	return NONE;
}

/* port: the co-op host's bringto command (hs.c). Every other player comes
to the host's first player in the level, or, with no room there, beside one
who already came. Returns whether anyone came. */
boolean players_coop_bring_to_host(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long arrived_unit_indices[NETWORK_GAME_MAXIMUM_PLAYER_COUNT + 1];
	short arrived_count = 0;
	short missed_count = 0;

	if (!network_coop_active() || game_connection() != _game_connection_network_server)
	{
		console_warning("bringto: only the host of a co-op game brings the players");
		return FALSE;
	}
	arrived_unit_indices[arrived_count++] = players_coop_host_unit();
	if (arrived_unit_indices[0] == NONE)
	{
		console_warning("bringto: the host has no player in the level");
		return FALSE;
	}
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		short arrived_index;

		if (player->unit_index == NONE || player->unit_index == arrived_unit_indices[0])
			continue;
		for (arrived_index = 0; arrived_index < arrived_count; arrived_index++)
		{
			long beside_index = arrived_unit_indices[arrived_index];

			if (player_teleport(iterator.datum_index, beside_index, &object_get(beside_index)->object.bounding_sphere_center))
				break;
		}
		if (arrived_index < arrived_count)
			arrived_unit_indices[arrived_count++] = player->unit_index;
		else
			missed_count++;
	}
	console_printf(FALSE, "bringto: %d brought, %d with no room", arrived_count - 1, missed_count);

	return arrived_count > 1;
}

/* co-op, each tick: records when each player became somewhere spawnable,
and where each last stood on the ground */
static void players_coop_note_on_foot(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;

	if (!network_coop_active())
		return;
	if (players_coop_state.ground_structure_bsp_index != global_structure_bsp_index_get())
	{
		players_coop_state.ground_structure_bsp_index = global_structure_bsp_index_get();
		csmemset(players_coop_state.has_ground_position, 0, sizeof(players_coop_state.has_ground_position));
	}
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index);
		long *since = &players_coop_state.spawnable_since[index];

		if (player_spawnable_beside(player) == NONE)
			*since = 0;
		else if (*since == 0)
			*since = game_time_get() + 1;
		if (player->unit_index != NONE && object_get_ultimate_parent(player->unit_index) == player->unit_index &&
			players_coop_unit_grounded(player->unit_index))
		{
			players_coop_state.ground_positions[index] = object_get(player->unit_index)->object.bounding_sphere_center;
			players_coop_state.has_ground_position[index] = TRUE;
		}
	}
}

/* Co-op host: TRUE if a new player has somewhere to spawn, i.e. a teammate
who has been spawnable for COOP_DISEMBARK_TICKS. While every teammate rides
an AI vehicle (Silent Cartographer's Pelican) or is held by the scripts
(Pillar of Autumn's cryo tube), the others spectate. */
static boolean players_coop_room_to_spawn(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		long since = players_coop_state.spawnable_since[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index)];

		if (player_spawnable_beside(player) != NONE && since != 0 && game_time_get() + 1 - since >= COOP_DISEMBARK_TICKS)
			return TRUE;
	}

	return FALSE;
}

/* Co-op host: moves a newly spawned player beside a teammate who is on foot
or in a player-driven vehicle (player_spawnable_beside). player_teleport tries
a few spots around each. Teammates are tried in turn so a big lobby spreads
out. FALSE if nobody has room; the player stays where they spawned. */
static boolean player_place_beside_teammate(
	long player_index)
{
	struct data_iterator iterator;
	struct player_datum *other;

	if (player_get(player_index)->unit_index == NONE)
		return FALSE;
	data_iterator_new(&iterator, player_data);
	while ((other = data_iterator_next(&iterator)) != NULL)
	{
		if (iterator.datum_index != player_index && player_spawnable_beside(other) != NONE &&
			player_teleport(player_index, other->unit_index, &object_get(other->unit_index)->object.bounding_sphere_center))
		{
			return TRUE;
		}
	}

	return FALSE;
}

/* Moves a respawned player beside the chosen teammate. In a massive game
the other spots tried are only teammates in that same group, so a failed
spot beside the anchor does not send them to a player off on their own.
Smaller games still try any teammate with room. FALSE leaves the player
where player_spawn put them, behind the anchor. */
static boolean players_coop_respawn_beside(
	long player_index,
	long anchor_unit_index)
{
	real_point3d anchor_position;
	struct data_iterator iterator;
	struct player_datum *other;
	real radius_squared;

	if (player_get(player_index)->unit_index == NONE)
		return FALSE;
	anchor_position = object_get(anchor_unit_index)->object.bounding_sphere_center;
	if (player_teleport(player_index, anchor_unit_index, &anchor_position))
		return TRUE;
	if (!players_coop_use_majority())
		return player_place_beside_teammate(player_index);

	radius_squared = COOP_MAJORITY_RADIUS * COOP_MAJORITY_RADIUS;
	data_iterator_new(&iterator, player_data);
	while ((other = data_iterator_next(&iterator)) != NULL)
	{
		if (iterator.datum_index == player_index || other->unit_index == NONE ||
			other->unit_index == anchor_unit_index || player_spawnable_beside(other) == NONE)
		{
			continue;
		}
		if (distance_squared3d(&anchor_position,
				&object_get(other->unit_index)->object.bounding_sphere_center) <= radius_squared &&
			player_teleport(player_index, other->unit_index,
				&object_get(other->unit_index)->object.bounding_sphere_center))
		{
			return TRUE;
		}
	}

	return FALSE;
}

void players_note_checkpoint(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;

	csmemset(&players_checkpoint, 0, sizeof(players_checkpoint));
	players_checkpoint.structure_bsp_index = global_structure_bsp_index_get();
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index);

		if (player->unit_index != NONE)
		{
			players_checkpoint.positions[index] = object_get(player->unit_index)->object.bounding_sphere_center;
			players_checkpoint.has_position[index] = TRUE;
			players_checkpoint.valid = TRUE;
		}
	}

	return;
}

/* Everyone back after all died: each where they were at the last checkpoint
(players_checkpoint_position), then those with no such spot beside the
others. Players who come back are spawned first, at the level's start. */
void players_respawn_at_checkpoint(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	boolean unplaced[NETWORK_GAME_MAXIMUM_PLAYER_COUNT] = { FALSE };

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		real_point3d const *position;

		if (player->unit_index != NONE || player->quit_out_of_game)
			continue;
		player_spawn(iterator.datum_index);
		position = players_checkpoint_position(iterator.datum_index);
		unplaced[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index)] = player->unit_index != NONE &&
			!(position && player_teleport(iterator.datum_index, NONE, position));
	}
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (unplaced[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index)])
			player_place_beside_teammate(iterator.datum_index);
	}
	/* port: a revert brings back the saved all_dead, FALSE; this brings no state
	back, so it is cleared here once anyone is back, or the next death would
	wait for a respawn that never comes: players_update_after_game neither
	respawns a player nor ends the game while everyone is dead) */
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index != NONE)
			players_globals->all_dead = FALSE;
	}

	return;
}

boolean player_position_switches_bsp(
	real_point3d const *position)
{
	struct scenario *scenario = global_scenario_get();
	short index;

	if (!position || !scenario || global_structure_bsp_index == NONE)
		return FALSE;
	/* port: a short counter stops at SHORT_MAX (a map's count) */
	for (index = 0; index < MIN(scenario->bsp_switch_trigger_volumes.count, SHORT_MAX); index++)
	{
		struct scenario_bsp_switch_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(
			&scenario->bsp_switch_trigger_volumes, index, struct scenario_bsp_switch_trigger_volume);

		if (volume->source_structure_bsp_index == global_structure_bsp_index &&
			scenario_trigger_volume_test_point(volume->trigger_volume_index, position))
		{
			return TRUE;
		}
	}

	return FALSE;
}

/* port: the trigger that switches away from the loaded structure BSP the
unit stands in, or NONE */
static short players_coop_bsp_switch_trigger(
	long unit_index)
{
	struct scenario *scenario = global_scenario_get();
	short index;

	/* port: a short counter stops at SHORT_MAX (a map's count) */
	for (index = 0; index < MIN(scenario->bsp_switch_trigger_volumes.count, SHORT_MAX); index++)
	{
		struct scenario_bsp_switch_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(
			&scenario->bsp_switch_trigger_volumes, index, struct scenario_bsp_switch_trigger_volume);

		if (volume->source_structure_bsp_index == global_structure_bsp_index &&
			scenario_trigger_volume_test_object(volume->trigger_volume_index, unit_index))
		{
			return index;
		}
	}

	return NONE;
}

/* port: a dedicated co-op server's loading zones (players_coop_bsp_switch_allowed):
whether more than half of the living players who are not away, on machines
that have the BSP, stand in zones from the loaded BSP to the one this zone
leads to. Those waiting are told how many more it needs (or the cooldown's
seconds), and once it switches everyone is told who crossed
(network_coop_note_bsp_switch) */
static boolean players_coop_bsp_switch_majority(
	short bsp_switch_trigger_volume_index)
{
	struct scenario *scenario = global_scenario_get();
	struct scenario_bsp_switch_trigger_volume *target = TAG_BLOCK_GET_ELEMENT(
		&scenario->bsp_switch_trigger_volumes, bsp_switch_trigger_volume_index, struct scenario_bsp_switch_trigger_volume);
	long crossing[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	struct data_iterator iterator;
	struct player_datum *player;
	long total = 0, in = 0;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		short trigger;

		if (player->unit_index == NONE || !network_coop_player_has_structure_bsp(iterator.datum_index) ||
			network_coop_player_away(iterator.datum_index))
		{
			continue;
		}
		total++;
		trigger = players_coop_bsp_switch_trigger(player->unit_index);
		if (trigger != NONE && TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, trigger,
			struct scenario_bsp_switch_trigger_volume)->destination_structure_bsp_index ==
				target->destination_structure_bsp_index && in < NETWORK_GAME_MAXIMUM_PLAYER_COUNT)
		{
			crossing[in++] = iterator.datum_index;
		}
	}
	if (in * 2 > total)
	{
		network_coop_note_bsp_switch(global_structure_bsp_index, target->destination_structure_bsp_index, crossing, in);
		return TRUE;
	}
	{
		long index, more = total / 2 + 1 - in;

		for (index = 0; index < in; index++)
			network_coop_tell_bsp_switch_waiting(crossing[index], more, in, total);
	}

	return FALSE;
}

/* port: whether a network co-op host lets any trigger switch the BSP yet.
After a switch it waits COOP_BSP_SWITCH_SETTLE_TICKS while the players are
brought in, then until every player's machine has loaded the new BSP, so no
client falls two switches behind. A client stuck longer than
COOP_BSP_SWITCH_WAIT_TICKS no longer holds the team. */
static boolean players_coop_bsp_switch_ready(
	void)
{
	long since = game_time_get() - players_coop_state.bsp_switch_time;
	struct data_iterator iterator;
	struct player_datum *player;

	if (since < COOP_BSP_SWITCH_SETTLE_TICKS)
		return FALSE;
	/* (and a dedicated server's cooldown between switches, so that no zone
	pair ping-pongs the team: server.coop_bsp_switch_cooldown_seconds) */
	if (since < network_coop_bsp_switch_cooldown_ticks())
		return FALSE;
	if (since >= COOP_BSP_SWITCH_WAIT_TICKS)
		return TRUE;
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index != NONE && !network_coop_player_has_structure_bsp(iterator.datum_index))
			return FALSE;
	}

	return TRUE;
}

/* port: whether a living player of the host's has a unit (on the host, its
local players) */
static boolean players_coop_host_alive(
	void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_LOCAL_PLAYERS; local_player_index++)
	{
		long player_index = local_player_get_player_index(local_player_index);

		if (player_index != NONE && player_get(player_index)->unit_index != NONE)
			return TRUE;
	}

	return FALSE;
}

/* port: whether the unit's crossing switches the BSP in network co-op. Only
the host's does, and brings the whole team to the host
(players_reconnect_to_structure_bsp), so no one running ahead or doubling
back drags the others through the level. With none of the host's players
alive anyone's does, so the team never waits on the host's respawn. Never
while the unit's machine still loads the host's BSP. */
static boolean players_coop_bsp_switch_allowed(
	long unit_index,
	short bsp_switch_trigger_volume_index)
{
	long player_index = unit_get(unit_index)->unit.player_index;

	if (!network_coop_player_has_structure_bsp(player_index))
		return FALSE;
	/* port: a dedicated server has no player of its own: its zones switch the
	BSP only once most of the living players who are not away stand in zones
	to the same BSP (server.coop_bsp_switch "majority"), so no one player
	drags the team back through the level */
	if (network_coop_bsp_switch_majority())
		return players_coop_bsp_switch_majority(bsp_switch_trigger_volume_index);
	return player_get(player_index)->local_player_index != NONE || !players_coop_host_alive();
}

/* port: network co-op host: whether a script's switch_bsp may switch the
BSP now. A campaign's scripts switch it for whoever stands in one of their
volumes ((volume_test_objects <volume> (players))). With one player in a
volume that switches to a BSP and another in the volume that switches back,
a continuous script would switch it back and forth each time round
(Operation Purgepoint's x05: twice a second), the level vanishing round
whoever is outside the overlap. So once a script has switched the BSP for a
volume's players (players_coop_note_script_bsp_switch), a continuous
script's switch back waits while a player still stands in that volume; it
asks again each time round, so it switches once they leave. Not in a
cutscene, whose scripts place the players themselves. */
boolean players_coop_script_bsp_switch_allowed(
	short structure_bsp_index,
	boolean asks_again)
{
	struct data_iterator iterator;
	struct player_datum *player;

	if (!network_coop_active() || game_connection() != _game_connection_network_server ||
		!players_coop_state.script_switch_held || !asks_again || !player_input_enabled() ||
		structure_bsp_index != players_coop_state.script_switch_from ||
		structure_bsp_index == global_structure_bsp_index)
	{
		return TRUE;
	}
	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index != NONE &&
			scenario_trigger_volume_test_object(players_coop_state.script_switch_volume, player->unit_index))
		{
			if (!players_coop_state.script_switch_logged)
			{
				players_coop_state.script_switch_logged = TRUE;
				error(_error_silent, "co-op: a script's switch back to structure bsp #%d waits while players stand in the volume that switched to #%d",
					(int)structure_bsp_index, (int)global_structure_bsp_index);
			}
			return FALSE;
		}
	}
	players_coop_state.script_switch_held = FALSE;

	return TRUE;
}

/* port: a script's switch_bsp switched the BSP from `from_structure_bsp_index`,
for the players its thread found in `trigger_volume_index` this tick (NONE:
for no volume's) */
void players_coop_note_script_bsp_switch(
	short from_structure_bsp_index,
	short trigger_volume_index)
{
	players_coop_state.script_switch_held = trigger_volume_index != NONE;
	players_coop_state.script_switch_volume = trigger_volume_index;
	players_coop_state.script_switch_from = from_structure_bsp_index;
	players_coop_state.script_switch_logged = FALSE;
}

/* port: tells a co-op client's players standing on a loading zone that the
host's crossing switches the BSP, at once and every
COOP_HOST_WAIT_MESSAGE_TICKS while they stand there */
static void players_coop_show_host_wait(
	void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_LOCAL_PLAYERS; local_player_index++)
	{
		long player_index = local_player_get_player_index(local_player_index);
		long unit_index = player_index != NONE ? player_get(player_index)->unit_index : NONE;
		long *time = &players_coop_state.host_wait_message_times[local_player_index];

		if (unit_index == NONE || players_coop_bsp_switch_trigger(unit_index) == NONE)
		{
			*time = 0;
			continue;
		}
		if (*time != 0 && game_time_get() - *time < COOP_HOST_WAIT_MESSAGE_TICKS)
			continue;
		*time = game_time_get();
		hud_print_message(local_player_index, L"Waiting for the host to cross");
	}
}

static void player_teleport_on_bsp_switch(
	long player_index,
	long source_unit_index,
	real_point3d const *position)
{
	struct player_datum *player;
	struct biped_datum *biped;
	struct biped_datum *source_biped;
	long unit_index;
	boolean outside_switch_trigger;
	boolean teleport_succeeded;

	player = player_get(player_index);
	unit_index = player->unit_index;
	biped = biped_try_and_get(unit_index);
	match_assert("c:\\halo\\SOURCE\\game\\players.c", 0x4CB,
		player_index!=NONE);
	match_assert("c:\\halo\\SOURCE\\game\\players.c", 0x4CC,
		position);
	if (biped)
	{
		/* port: in network co-op a loading zone brings the whole team to
		whoever crossed it, the host (players_coop_bsp_switch_allowed).
		Only one BSP is ever loaded, so anyone left elsewhere would stand
		outside it, or on a trigger that switches it straight back
		(players_update_after_game waits for players_coop_bsp_switch_ready
		before another switch). */
		if (network_coop_active())
		{
			outside_switch_trigger = TRUE;
		}
		else if (players_globals->pending_teleport_starting_location_index != NONE &&
			!scenario_trigger_volume_test_object(
				TAG_BLOCK_GET_ELEMENT(
					&global_scenario_get()->bsp_switch_trigger_volumes,
					players_globals->pending_teleport_starting_location_index,
					struct scenario_bsp_switch_trigger_volume)->trigger_volume_index,
				unit_index))
		{
			outside_switch_trigger = TRUE;
		}
		else
		{
			outside_switch_trigger = FALSE;
		}

		if (scenario_leaf_index_from_point(
			&biped->object.bounding_sphere_center) == NONE ||
			outside_switch_trigger)
		{
			if (biped->object.parent_object_index != NONE)
			{
				source_biped = biped_get(source_unit_index);
				if (biped->object.parent_object_index !=
					source_biped->object.parent_object_index)
				{
					unit_exit_seat_end(unit_index);
				}
			}

			if (biped->object.parent_object_index == NONE)
			{
				teleport_succeeded = player_teleport_internal(
					player_index,
					source_unit_index,
					position);
				/* port: a big co-op team runs out of room around the
				crosser, so the rest go beside whoever is already in */
				if (!teleport_succeeded && network_coop_active())
					teleport_succeeded = player_place_beside_teammate(player_index);
			}
			else
			{
				teleport_succeeded = TRUE;
			}
			players_globals->respawn_failed = !teleport_succeeded;
		}
	}

	return;
}

void players_reconnect_to_structure_bsp(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	struct scenario *scenario;
	struct scenario_bsp_switch_trigger_volume *bsp_switch;
	struct scenario_cutscene_flag *cutscene_flag;
	real_point3d teleport_position;
	long source_unit_index;
	boolean teleport_position_valid;
	boolean found_player;
	short cutscene_flag_index;
	long player_unit_index;
	short pass;

	/* port: a hold belongs to the BSP just left. A scripted transition
	installs its new hold after the reconnect callbacks return. */
	players_coop_state.script_switch_held = FALSE;

	/* port: also on a network co-op host, whose other players are remote */
	if (players_globals->pending_teleport_starting_location_index != NONE &&
		(players_globals->local_player_count > 1 ||
			(network_coop_active() && game_connection() == _game_connection_network_server)))
	{
		scenario = global_scenario_get();
		bsp_switch = TAG_BLOCK_GET_ELEMENT(
			&scenario->bsp_switch_trigger_volumes,
			players_globals->pending_teleport_starting_location_index,
			struct scenario_bsp_switch_trigger_volume);
		source_unit_index = NONE;
		found_player = FALSE;
		teleport_position_valid = FALSE;
		cutscene_flag_index = bsp_switch->cutscene_flag_index;
		if (cutscene_flag_index != NONE)
		{
			real adjustment = 0.f;

			cutscene_flag = TAG_BLOCK_GET_ELEMENT(
				&scenario->cutscene_flags,
				cutscene_flag_index,
				struct scenario_cutscene_flag);
			teleport_position = cutscene_flag->position;
			while (adjustment < 0.3f &&
				collision_test_point(
					FLAG(_collision_test_front_facing_surfaces_bit) |
						FLAG(_collision_test_ignore_invisible_surfaces_bit) |
						FLAG(_collision_test_structure_bit) |
						FLAG(_collision_test_objects_scenery_bit),
					&teleport_position,
					NONE))
			{
				teleport_position.z += 0.05f;
				adjustment += 0.05f;
			}
			teleport_position_valid = adjustment < 0.3f;
		}

		/* port: this machine's players first (the network co-op host's, whose
		crossing switched: players_coop_bsp_switch_allowed), not a client
		waiting on the trigger for them */
		for (pass = 0; pass < 2 && !found_player; pass++)
		{
			data_iterator_new(&iterator, player_data);
			while ((player = data_iterator_next(&iterator)) && !found_player)
			{
				player_unit_index = player->unit_index;
				if (pass == 0 && player->local_player_index == NONE)
					continue;
				if (player_unit_index != NONE &&
					players_globals->pending_teleport_starting_location_index != NONE)
				{
					if (is_player_in_trigger(
						players_globals->pending_teleport_starting_location_index,
						player_unit_index))
					{
						real_point3d biped_base;
						real biped_height;
						real biped_width;
						long cluster_index;

						biped_get_physics_pill(
							player->unit_index,
							&biped_base,
							&biped_height,
							&biped_width);
						cluster_index = scenario_leaf_index_from_point(&biped_base) == NONE ?
							NONE :
							TAG_BLOCK_GET_ELEMENT(
								&global_structure_bsp_get()->leaves,
								scenario_leaf_index_from_point(&biped_base) & LONG_MAX,
								struct structure_leaf)->cluster_index;
						if (cluster_index != NONE)
						{
							if (!teleport_position_valid)
							{
								teleport_position = biped_base;
							}
							else
							{
								teleport_position.z += biped_width;
							}

							source_unit_index = player->unit_index;
							found_player = TRUE;
						}
					}
				}
			}
		}

		/* port: in network co-op, if whoever crossed isn't in the new BSP yet,
		the others gather to a player who is and stands on no switch trigger,
		so nobody is left to switch it straight back */
		if (!found_player && network_coop_active())
		{
			data_iterator_new(&iterator, player_data);
			while ((player = data_iterator_next(&iterator)) != NULL && !found_player)
			{
				struct object_datum *unit = object_try_and_get(player->unit_index);

				if (unit && scenario_leaf_index_from_point(&unit->object.bounding_sphere_center) != NONE &&
					players_coop_bsp_switch_trigger(player->unit_index) == NONE)
				{
					source_unit_index = player->unit_index;
					teleport_position = unit->object.position;
					found_player = TRUE;
				}
			}
		}

		match_vassert(
			"c:\\halo\\SOURCE\\game\\players.c",
			0x63E,
			found_player,
			"no players in the bsp");
		/* port: all players, not just local ones (the same set in split screen) */
		if (found_player)
		{
			data_iterator_new(&iterator, player_data);
			while ((player = data_iterator_next(&iterator)) != NULL)
			{
				if (player->unit_index != NONE &&
					player->unit_index != source_unit_index)
				{
					player_teleport_on_bsp_switch(
						iterator.datum_index,
						source_unit_index,
						&teleport_position);
					player->cluster_index = NONE;
				}
			}
		}
		players_globals->pending_teleport_starting_location_index = NONE;
	}

	data_iterator_new(&iterator, player_data);
	while (player = data_iterator_next(&iterator))
		player->cluster_index = NONE;

	return;
}

boolean unit_should_autopick_weapon(
	long unit_index,
	long weapon_index)
{
	struct weapon_datum *weapon;
	struct weapon_definition *weapon_definition;
	long weapon_count;
	boolean result;

	weapon = weapon_try_and_get(weapon_index);
	weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_count = unit_get_weapon_count(unit_index);

	if ((unit_approve_weapon_pickup(unit_index, weapon_index) &&
		TEST_FLAG(weapon_definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit)) ||
		weapon_count == 0 ||
		/* port: and in multiplayer (campaign's only), a second weapon into
		the empty slot, readied (unit_add_weapon_to_inventory) */
		(unit_approve_weapon_pickup(unit_index, weapon_index) &&
			weapon_count < 2) ||
		game_engine_force_autopickup(unit_index, weapon_index))
	{
		result = TRUE;
	}
	else
	{
		result = FALSE;
	}

	return result;
}

static long players_compute_local_player_count(
	void)
{
	long local_player_count = 0;
	short local_player_index;

	for (local_player_index = 0;
		local_player_index < MAXIMUM_LOCAL_PLAYERS;
		local_player_index++)
	{
		if (players_globals->local_players[local_player_index] != NONE)
			local_player_count++;
	}

	return local_player_count;
}

/* Reset the per-tick interaction proposal before scanning nearby objects. */
static void player_reset_action_result(
	long player_index)
{
	struct player_datum *player;

	player = player_get(player_index);
	player->action_result = _player_action_result_reload;
	player->action_object_index = NONE;

	return;
}

static boolean player_handle_weapon_swap(
	long player_index)
{
	struct player_datum *player;
	struct unit_datum *unit;
	struct weapon_datum *weapon;
	boolean result;

	player = player_get(player_index);
	unit = unit_get(player->unit_index);
	result = FALSE;
	if (!players_decide_pickups())
		return result;
	/* port: do not swap or pick up weapons/powerups while in Forge Monitor mode */
	if (player->unit_index != NONE && forge_is_unit_in_monitor_mode(player->unit_index))
		return result;
	switch (player->action_result)
	{
	case _player_action_result_swap_for_weapon:
		if (unit_drop_selected_weapon(player->unit_index) &&
			unit_add_weapon_to_inventory(
				player->unit_index,
				player->action_object_index,
				TRUE))
		{
			weapon = weapon_get(player->action_object_index);
			hud_picked_up_weapon(
				player->local_player_index,
				weapon->definition_index);
			player_network_picked_up(player, player_index, _network_pickup_weapon, weapon->definition_index, 0);
			player_control_unzoom(player->unit_index);
		}
		result = TRUE;
		break;

	case _player_action_result_add_weapon_to_inventory:
		if (unit_add_weapon_to_inventory(
			player->unit_index,
			player->action_object_index,
			TRUE))
		{
			weapon = weapon_get(player->action_object_index);
			hud_picked_up_weapon(
				player->local_player_index,
				weapon->definition_index);
			player_network_picked_up(player, player_index, _network_pickup_weapon, weapon->definition_index, 0);
		}
		break;
	}

	return result;
}

boolean player_handle_powerup(
	long player_index,
	short powerup_type,
	short duration)
{
	struct player_datum *player;
	struct unit_datum *unit;

	player = player_get(player_index);
	match_assert("c:\\halo\\SOURCE\\game\\players.c", 0xAEE,
		powerup_type>=0 && powerup_type<NUMBER_OF_PLAYER_POWERUPS);

	if (powerup_type == _player_powerup_active_camouflage)
	{
		long unit_index = player->unit_index;

		unit = unit_get(unit_index);
		if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
			return FALSE;
	}

	if (player->powerup_durations[powerup_type] == 0)
		player_powerup_on(player_index, powerup_type);
	else if (!game_engine_running())
		player_powerup_additional(player_index, powerup_type);

	player->powerup_durations[powerup_type] += duration;

	return TRUE;
}

void player_handle_powerup_minor(
	long player_index,
	short powerup_type,
	short duration)
{
	struct player_datum *player;

	player = player_get(player_index);
	match_assert("c:\\halo\\SOURCE\\game\\players.c", 0xB19,
		powerup_type>=0 && powerup_type<NUMBER_OF_PLAYER_POWERUPS);

	if (player->powerup_durations[powerup_type] == 0)
		player_powerup_on(player_index, powerup_type);

	player->powerup_durations[powerup_type] =
		MAX(player->powerup_durations[powerup_type], duration);

	return;
}

static void player_over_shield_screen_effect(
	long player_index)
{
	struct player_datum *player;

	if (player_index != NONE)
	{
		player = player_get(player_index);
		if (player->local_player_index != NONE)
		{
			struct screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function =
				over_shield_screen_flash_fade_function;
			screen_flash.type =
				players_static_data.screen_flash_parameters[0].type;
			screen_flash.priority = 2;
			screen_flash.duration =
				players_static_data.screen_flash_parameters[0].duration;
			screen_flash.max_intensity =
				players_static_data.screen_flash_parameters[0].maximum_intensity;
			screen_flash.zero_scale_factor = 0.f;
			screen_flash.screen_flash_color.alpha =
				over_shield_screen_flash_alpha;
			screen_flash.screen_flash_color.red =
				players_static_data.screen_flash_parameters[0].red;
			screen_flash.screen_flash_color.green =
				over_shield_screen_flash_green;
			screen_flash.screen_flash_color.blue =
				players_static_data.screen_flash_parameters[0].green;
			player_effect_screen_flash(player_index, &screen_flash, 1.f);
		}
	}

	return;
}

static void player_active_camo_screen_effect(
	long player_index)
{
	struct player_datum *player;

	if (player_index != NONE)
	{
		player = player_get(player_index);
		if (player->local_player_index != NONE)
		{
			struct screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function =
				active_camo_screen_flash_fade_function;
			screen_flash.type =
				players_static_data.screen_flash_parameters[1].type;
			screen_flash.priority = 2;
			screen_flash.duration =
				players_static_data.screen_flash_parameters[1].duration;
			screen_flash.max_intensity =
				players_static_data.screen_flash_parameters[1].maximum_intensity;
			screen_flash.zero_scale_factor = 0.f;
			screen_flash.screen_flash_color.alpha =
				active_camo_screen_flash_alpha;
			screen_flash.screen_flash_color.red =
				players_static_data.screen_flash_parameters[1].red;
			screen_flash.screen_flash_color.green =
				players_static_data.screen_flash_parameters[1].green;
			screen_flash.screen_flash_color.blue =
				active_camo_screen_flash_blue;
			player_effect_screen_flash(player_index, &screen_flash, 1.f);
		}
	}

	return;
}

static void player_health_pack_screen_effect(
	long player_index)
{
	struct player_datum *player;

	if (player_index != NONE)
	{
		player = player_get(player_index);
		if (player->local_player_index != NONE)
		{
			struct screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = 1;
			screen_flash.type = 6;
			screen_flash.priority = 2;
			screen_flash.duration = 2.f;
			screen_flash.max_intensity = 0.5f;
			screen_flash.zero_scale_factor = 0.f;
			screen_flash.screen_flash_color.alpha = 1.f;
			screen_flash.screen_flash_color.red = 0.917647f;
			screen_flash.screen_flash_color.green = 0.917647f;
			screen_flash.screen_flash_color.blue = 0.917647f;
			player_effect_screen_flash(player_index, &screen_flash, 1.f);
		}
	}

	return;
}

/* HCEA authenticates this helper and both callers. Keep the ordinary call
   topology even when VC7 chooses to inline one call site. */
static void player_powerup_on(
	long player_index,
	short powerup_type)
{
	struct player_datum *player;
	struct unit_datum *unit;

	player = player_get(player_index);
	unit = unit_get(player->unit_index);
	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, TRUE);
		unit->unit.cause_for_camo_regrowth = cause_for_camo_regrowth_default;
		break;
	}

	return;
}

/* HCEA authenticates the additional/off helpers and their call topology. */
static void player_powerup_additional(
	long player_index,
	short powerup_type)
{
	struct player_datum *player;
	struct unit_datum *unit;

	player = player_get(player_index);
	unit = unit_get(player->unit_index);
	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_super_camouflaged_bit, TRUE);
		break;
	}

	return;
}

static void player_powerup_off(
	long player_index,
	short powerup_type)
{
	struct player_datum *player;
	struct unit_datum *unit;

	player = player_get(player_index);
	unit = unit_get(player->unit_index);
	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, FALSE);
		break;
	}

	return;
}

static void player_set_action_result(
	long player_index,
	short action_result,
	long object_index,
	short seat_index)
{
	struct player_datum *player;
	real_point3d const *unit_position;
	real_point3d const *current_position;
	real_point3d const *new_position;
	boolean set_action = FALSE;

	player = player_get(player_index);
	if (action_result == _player_action_result_flip_vehicle)
	{
		set_action = TRUE;
	}
	else if (action_result == player->action_result)
	{
		unit_position = &object_get(player->unit_index)->object.position;
		current_position =
			&object_get(player->action_object_index)->object.position;
		new_position = &object_get(object_index)->object.position;
		set_action = distance3d(unit_position, current_position) >
			distance3d(unit_position, new_position);
	}
	else if (action_result > player->action_result)
	{
		set_action = TRUE;
	}

	if (set_action)
	{
		player->action_result = action_result;
		player->action_object_index = object_index;
		player->action_seat_index = seat_index;
	}

	return;
}

static void player_examine_nearby_unit(
	long player_index,
	long unit_index)
{
	/* port: the legacy biped interaction remains empty outside MCC. */
	short seat_index;
	if (mcc_seat_nearby(player_index, unit_index, &seat_index))
		player_set_action_result(player_index, _player_action_result_enter_vehicle, unit_index, seat_index);
	return;
}

static void player_examine_nearby_vehicle(
	long player_index,
	long vehicle_index)
{
	struct player_datum *player;
	struct players_vehicle_datum *vehicle;
	struct unit_datum *unit;
	struct game_globals_player_control *player_control;
	real flipping_angle;
	short seat_state;

	player = player_get(player_index);
	vehicle = (struct players_vehicle_datum *)vehicle_get(vehicle_index);
	if (!TEST_FLAG(vehicle->object.damage_flags, _object_dead_bit))
	{
		player_control = TAG_BLOCK_GET_ELEMENT(
			&scenario_get_game_globals()->player_control,
			0,
			struct game_globals_player_control);
		flipping_angle =
			(_pi * 0.5f) - player_control->minimum_vehicle_flipping_angle;
		if (vehicle_get(vehicle_index)->object.up.k > (real)cos(flipping_angle))
		{
			if (!unit_overcharged(player->unit_index))
			{
				unit = unit_get(player->unit_index);
				if (magnitude_squared3d(&unit->object.translational_velocity) < 0.01f)
				{
					if (magnitude_squared3d(
						&((struct players_vehicle_datum *)vehicle_get(
							vehicle_index))->object.angular_velocity) <
						0.01f)
					{
						short seat_index;

						seat_index = NONE;
						seat_state = unit_find_nearby_seat(
							player->unit_index,
							vehicle_index,
							&seat_index);
						switch (seat_state)
						{
						case _unit_nearby_seat_available:
							if (seat_index == NONE)
							{
								display_assert(
									"seat_index != NONE",
									"c:\\halo\\SOURCE\\game\\players.c",
									0x83C,
									TRUE);
								system_exit(-1);
							}
							player_set_action_result(
								player_index,
								_player_action_result_enter_vehicle,
								vehicle_index,
								seat_index);
							break;

						case _unit_nearby_seat_occupied:
							if (seat_index == NONE)
							{
								display_assert(
									"seat_index != NONE",
									"c:\\halo\\SOURCE\\game\\players.c",
									0x841,
									TRUE);
								system_exit(-1);
							}
							player_set_action_result(
								player_index,
								_player_action_result_evict_from_vehicle,
								vehicle_index,
								seat_index);
							break;
						}
					}
				}
			}
		}
		else if (!TEST_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit) &&
			vehicle->unit.driver_object_index == NONE)
		{
			player_set_action_result(
				player_index,
				_player_action_result_flip_vehicle,
				vehicle_index,
				NONE);
		}
	}

	return;
}

static void player_examine_nearby_item(
	long player_index,
	long item_index)
{
	struct player_datum *player;
	struct unit_datum *unit;
	struct item_datum *item;
	struct item_datum *equipment;
	struct equipment_definition *equipment_definition;
	struct equipment_definition *current_equipment_definition;
	long current_equipment_index;

	player = player_get(player_index);
	unit = unit_get(player->unit_index);
	item = item_get(item_index);
	/* port: do not pick up ammo, grenades, weapons, or equipment or show pickup prompts while in Forge Monitor mode */
	if (player->unit_index != NONE && forge_is_unit_in_monitor_mode(player->unit_index))
	{
		return;
	}
	if (item->object.parent_object_index != NONE ||
		item->item.ignore_object_index == player->unit_index)
	{
		return;
	}

	{
		short inventory_index;
		short ammunition_count;
		long inventory_item_index;

		for (inventory_index = 0;
			inventory_index < MAXIMUM_WEAPONS_PER_UNIT;
			inventory_index++)
		{
			inventory_item_index =
				unit->unit.weapon_object_indices[inventory_index];
			if (inventory_item_index != NONE && players_decide_pickups() &&
				weapon_handle_potential_inventory_item(
					inventory_item_index,
					item_index,
					player->local_player_index,
					&ammunition_count))
			{
				if (ammunition_count > 0)
				{
					hud_picked_up_ammunition(
						player->local_player_index,
						weapon_get(inventory_item_index)->definition_index,
						ammunition_count);
					player_network_picked_up(player, player_index, _network_pickup_ammunition,
						weapon_get(inventory_item_index)->definition_index, ammunition_count);
				}
				break;
			}
		}
	}

	equipment = equipment_try_and_get(item_index);
	if (equipment)
	{
		equipment_definition = equipment_definition_get(equipment->definition_index);
		if (equipment_definition->equipment.powerup_type == _equipment_powerup_grenade)
		{
			if (players_decide_pickups() && unit_add_grenade_to_inventory(player->unit_index, item_index))
			{
				hud_picked_up_grenade(
					player->local_player_index,
					equipment->definition_index);
				player_network_picked_up(player, player_index, _network_pickup_grenade, equipment->definition_index, 0);
			}
		}
		else if (equipment_definition->equipment.powerup_type != _equipment_powerup_none)
		{
			current_equipment_index = unit_get_current_equipment(player->unit_index);
			if (current_equipment_index == NONE)
			{
				if (players_decide_pickups())
					player_handle_powerup_equipment(player_index, item_index);
			}
			else
			{
				/* BUG (original): January code and the HCEA disassembly both
				 * re-fetch the current equipment but then use the nearby
				 * equipment's definition again. A corrected build should pass
				 * equipment_get(current_equipment_index)->definition_index to
				 * equipment_definition_get below. */
				equipment_get(current_equipment_index);
				current_equipment_definition =
					equipment_definition_get(equipment->definition_index);
				if (equipment_definition->equipment.powerup_type !=
					current_equipment_definition->equipment.powerup_type)
				{
					player_set_action_result(
						player_index,
						_player_action_result_swap_for_powerup,
						item_index,
						NONE);
				}
			}
		}
	}

	{
		struct weapon_datum *weapon;
		struct weapon_datum *current_weapon;
		struct weapon_definition *weapon_definition;
		struct weapon_definition *current_weapon_definition;
		long current_weapon_index;
		long weapon_count;
		long weapon_item_index;
		boolean weapon_trigger_active;
		boolean current_weapon_does_not_count;

		weapon_item_index = item_index;
		weapon = weapon_try_and_get(weapon_item_index);
		if (!weapon || !unit_can_use_weapon(player->unit_index, weapon_item_index))
		{
			return;
		}

		weapon_definition = weapon_definition_get(weapon->definition_index);
		weapon_trigger_active =
			TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit) ||
			TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_secondary_trigger_bit);
		current_weapon_index = unit_inventory_get_weapon(
			player->unit_index,
			unit_get(player->unit_index)->unit.current_weapon_index);
		weapon_count = unit_get_weapon_count(player->unit_index);
		current_weapon_does_not_count = FALSE;
		if (weapon_count >= 2 &&
			current_weapon_index != NONE &&
			!TEST_FLAG(
				weapon_definition->weapon.flags,
				_weapon_doesnt_count_toward_maximum_bit))
		{
			current_weapon = weapon_get(current_weapon_index);
			current_weapon_definition =
				weapon_definition_get(current_weapon->definition_index);
			if (TEST_FLAG(
				current_weapon_definition->weapon.flags,
				_weapon_doesnt_count_toward_maximum_bit))
			{
				current_weapon_does_not_count = TRUE;
			}
		}

		if (weapon_trigger_active &&
			TEST_FLAG(weapon_definition->weapon.flags, _weapon_must_be_readied_bit))
		{
			return;
		}

		if (unit_should_autopick_weapon(player->unit_index, weapon_item_index))
		{
			if (players_decide_pickups() &&
				unit_add_weapon_to_inventory(
				player->unit_index,
				weapon_item_index,
				TRUE))
			{
				hud_picked_up_weapon(
					player->local_player_index,
					weapon_get(weapon_item_index)->definition_index);
				player_network_picked_up(player, player_index, _network_pickup_weapon,
					weapon_get(weapon_item_index)->definition_index, 0);
				player_control_unzoom(player->unit_index);
			}
		}
		else if (!current_weapon_does_not_count &&
			unit_approve_weapon_swap(player->unit_index, weapon_item_index))
		{
			current_weapon = weapon_try_and_get(current_weapon_index);
			if (weapon_count == 1 &&
				current_weapon &&
				current_weapon->definition_index != weapon->definition_index)
			{
				player_set_action_result(
					player_index,
					_player_action_result_add_weapon_to_inventory,
					weapon_item_index,
					NONE);
			}
			else
			{
				player_set_action_result(
					player_index,
					_player_action_result_swap_for_weapon,
					weapon_item_index,
					NONE);
			}
		}
	}

	return;
}

static void player_examine_nearby_device(
	long player_index,
	long device_index)
{
	struct player_datum *player;
	struct unit_datum *unit;
	struct device_datum *device;
	real_point3d camera;

	player = player_get(player_index);
	unit = unit_get(player->unit_index);
	device = device_get(device_index);
	unit_get_camera_position(player->unit_index, &camera);
	if (fast_vector_intersects_sphere(
		&camera,
		&unit->unit.aiming_vector,
		&device->object.bounding_sphere_center,
		device->object.bounding_sphere_radius) &&
		device_frontfacing(device_index, &camera, &unit->unit.aiming_vector) &&
		device_can_change_position(device_index))
	{
		player_set_action_result(
			player_index,
			_player_action_result_touch_device,
			device_index,
			NONE);
	}

	return;
}

static void player_handle_powerup_equipment(
	long player_index,
	long equipment_index)
{
	struct player_datum *player;
	struct item_datum *equipment;
	struct equipment_definition *equipment_definition;
	short powerup_type;
	short duration;
	long powerup_index;

	player = player_get(player_index);
	equipment = equipment_get(equipment_index);
	equipment_definition = equipment_definition_get(equipment->definition_index);
	duration = (short)(equipment_definition->equipment.powerup_time * 30.f);
	if (duration <= 0)
		return;

	powerup_type = equipment_definition->equipment.powerup_type;
	if (powerup_type == _equipment_powerup_double_speed)
	{
		players_globals->double_speed_ticks += duration;
		game_set_players_are_double_speed(TRUE);
	}
	else if (powerup_type == _equipment_powerup_overshield)
	{
		if (!object_double_charge_shield(player->unit_index))
			return;
		player_over_shield_screen_effect(player_index);
	}
	else if (powerup_type == _equipment_powerup_health)
	{
		if (!object_restore_body(player->unit_index))
			return;
		player_health_pack_screen_effect(player_index);
	}
	else
	{
		switch (powerup_type)
		{
		case _equipment_powerup_active_camouflage:
			powerup_index = 0;
			break;

		case _equipment_powerup_full_spectrum_vision:
			powerup_index = 1;
			break;

		default:
			display_assert(
				NULL,
				"c:\\halo\\SOURCE\\game\\players.c",
				0xACB,
				TRUE);
			system_exit(-1);
		}

		if (!player_handle_powerup(player_index, (short)powerup_index, duration))
			return;
		if ((short)powerup_index == 0)
			player_active_camo_screen_effect(player_index);
	}

	equipment = equipment_get(equipment_index);
	hud_picked_up_powerup(
		(unsigned short)player->local_player_index,
		equipment->definition_index);
	player_network_picked_up(player, player_index, _network_pickup_powerup, equipment->definition_index, 0);
	if (player->local_player_index != NONE)
		equipment_handle_pickup(equipment_index);
	object_delete(equipment_index);

	return;
}

void players_handle_deleted_object(
	long deleted_object_index)
{
	struct data_iterator iterator;
	struct player_datum *player;
	struct object_datum *object;

	object = object_get(deleted_object_index);
	if (TEST_FLAG(_object_mask_unit, object->object.type))
	{
		data_iterator_new(&iterator, player_data);
		while (player = data_iterator_next(&iterator))
		{
			if (player->unit_index == deleted_object_index)
				player_died(iterator.datum_index);
		}
	}

	return;
}

static void player_examine_nearby_objects(
	long player_index)
{
	struct player_datum *player;
	struct unit_datum *unit;
	struct object_datum *object;
	long object_indices[16];
	short object_count;
	short object_number;

	player = player_get(player_index);
	if (player->unit_index != NONE)
	{
		unit = unit_get(player->unit_index);
		if (unit->object.parent_object_index == NONE)
		{
			object_count = objects_in_sphere(
				0,
				_object_mask_player_interaction,
				&unit->object.location,
				&unit->object.bounding_sphere_center,
				unit->object.bounding_sphere_radius,
				object_indices,
				NUMBEROF(object_indices));
			for (object_number = 0; object_number < object_count; object_number++)
			{
				object = object_get(object_indices[object_number]);
				switch (object->object.type)
				{
				case _object_type_biped:
					player_examine_nearby_unit(player_index, object_indices[object_number]);
					break;

				case _object_type_vehicle:
					player_examine_nearby_vehicle(player_index, object_indices[object_number]);
					break;

				case _object_type_weapon:
				case _object_type_equipment:
					player_examine_nearby_item(player_index, object_indices[object_number]);
					break;

				case _object_type_control:
					player_examine_nearby_device(player_index, object_indices[object_number]);
					break;
				}
			}
		}
	}

	return;
}

static long create_weapon(
	struct scenario_starting_profile_weapon const *starting_weapon,
	long unit_index)
{
	struct object_placement_data placement_data;
	struct weapon_datum *weapon;
	long weapon_index;

	weapon_index = NONE;
	if (starting_weapon->weapon.index != NONE)
	{
		object_placement_data_new(
			&placement_data,
			starting_weapon->weapon.index,
			unit_index);
		weapon_index = object_new(&placement_data);
		/* port: only a weapon gets a weapon's rounds (a map's tag reference
		can name any object; its datum was written as a weapon's). Anything
		else isn't kept */
		if (weapon_index != NONE &&
			object_get(weapon_index)->object.type != _object_type_weapon)
		{
			static boolean reported = FALSE;

			if (!reported)
			{
				reported = TRUE;
				error(_error_silent, "### ERROR starting weapon %s isn't a weapon",
					tag_get_name(starting_weapon->weapon.index));
			}
			object_delete(weapon_index);
			weapon_index = NONE;
		}
		if (weapon_index != NONE)
		{
			weapon = weapon_get(weapon_index);
			weapon->weapon.magazines[0].rounds_total =
				starting_weapon->rounds_total;
			weapon->weapon.magazines[0].rounds_loaded =
				starting_weapon->rounds_loaded;
		}
	}

	return weapon_index;
}

void player_add_equipment(
	long unit_index,
	short starting_profile_index,
	boolean reset_equipment)
{
	struct unit_datum *unit;
	struct scenario_starting_profile *starting_profile;
	struct scenario *scenario;
	long weapon_index;
	short grenade_index;

	if (unit_index != NONE && starting_profile_index != NONE)
	{
		unit = unit_try_and_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			scenario = global_scenario_get();
			starting_profile = TAG_BLOCK_GET_ELEMENT(
				&scenario->starting_profiles,
				starting_profile_index,
				struct scenario_starting_profile);

			if (reset_equipment)
			{
				unit_delete_all_weapons(unit_index);
				unit->object.shield_vitality = 0.f;
				unit->object.body_vitality = 0.f;
				*(short *)unit->unit.grenade_counts = 0;
			}

			if (starting_profile->primary_weapon.weapon.index != NONE)
			{
				weapon_index = create_weapon(
					&starting_profile->primary_weapon,
					unit_index);
				if (weapon_index != NONE &&
					!unit_add_weapon_to_inventory(
						unit_index,
						weapon_index,
						reset_equipment != FALSE))
				{
					error(2, "Could not attach starting weapon to player");
					object_delete(weapon_index);
				}
			}

			if (starting_profile->secondary_weapon.weapon.index != NONE)
			{
				weapon_index = create_weapon(
					&starting_profile->secondary_weapon,
					unit_index);
				if (weapon_index != NONE &&
					!unit_add_weapon_to_inventory(
						unit_index,
						weapon_index,
						FALSE))
				{
					error(2, "Could not attach starting weapon to player");
					object_delete(weapon_index);
				}
			}

			unit->object.shield_vitality +=
				starting_profile->starting_shield_modifier;
			unit->object.body_vitality +=
				starting_profile->starting_health_modifier;
			/* port: MCC's expanded grenade types of the starting profile */
			mcc_player_profile_grenades(unit_index, starting_profile, reset_equipment);
			unit = (struct unit_datum *)unit->unit.grenade_counts;
			starting_profile =
				(struct scenario_starting_profile *)starting_profile->grenade_counts;
			grenade_index = NUMBER_OF_UNIT_GRENADE_TYPES;
			do
			{
				*(byte *)unit += *(byte *)starting_profile;
				starting_profile = (struct scenario_starting_profile *)(
					(byte *)starting_profile + 1);
				unit = (struct unit_datum *)((byte *)unit + 1);
			}
			while (--grenade_index);
		}
	}

	return;
}

void player_aiming_vector_from_facing(
	long player_index,
	real_vector3d *aiming_vector,
	real_euler_angles2d const *facing)
{
	struct player_datum *player;
	struct unit_datum *unit;
	struct players_vehicle_datum *vehicle;
	struct unit_definition *vehicle_definition;
	struct unit_seat *seat;
	real_matrix4x3 rotation;

	player = player_get(player_index);
	vector3d_from_euler_angles2d(aiming_vector, facing);
	if (player->unit_index != NONE)
	{
		unit = unit_get(player->unit_index);
		if (unit->object.parent_object_index != NONE)
		{
			vehicle = (struct players_vehicle_datum *)object_try_and_get_and_verify_type(
				unit->object.parent_object_index,
				_object_mask_vehicle);
			if (vehicle)
			{
				vehicle_definition = vehicle_definition_get(
					vehicle->definition_index);
				seat = TAG_BLOCK_GET_ELEMENT(
					&vehicle_definition->unit.seats,
					unit->unit.parent_seat_index,
					struct unit_seat);
				if (!TEST_FLAG(seat->flags, _unit_seat_third_person_camera_bit))
				{
					cross_product3d(
						&vehicle->object.up,
						global_right3d,
						&rotation.forward);
					if (normalize3d(&rotation.forward) == 0.f)
					{
						cross_product3d(
							&vehicle->object.up,
							global_down3d,
							&rotation.forward);
						normalize3d(&rotation.forward);
					}
					matrix4x3_rotation_from_vectors(
						&rotation,
						&rotation.forward,
						&vehicle->object.up);
					matrix4x3_transform_normal(
						&rotation,
						aiming_vector,
						aiming_vector);
				}
			}
		}
	}

	return;
}

/* port: the main menu's scene takes no input (game_time.c's
game_time_menu_scene), so the queues may have none for it: its players
stand idle. Returns whether that is the case. */
static boolean players_idle_actions(
	struct player_action *actions)
{
	short index;

	if (!game_time_menu_scene())
		return FALSE;
	for (index = 0; index < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; index++)
	{
		csmemset(&actions[index], 0, sizeof(actions[index]));
		actions[index].desired_weapon_index = NONE;
		actions[index].desired_grenade_index = NONE;
		actions[index].desired_zoom_level = NONE;
	}

	return TRUE;
}

void players_update_before_game(
	void)
{
	struct player_action actions[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	struct data_iterator iterator;
	struct player_datum *player;
	struct unit_datum *unit;
	struct player_action *action;
	struct unit_control_data control_data;
	long weapon_index;
	short action_index;

	profile_enter(PLAYERS_UPDATE_BEFORE_GAME_PROFILE);
	players_coop_note_on_foot();
	players_coop_rescue_stranded();
	/* port: or the main menu's scene's idle players (players_idle_actions) */
	if (update_client_dequeue(actions) || players_idle_actions(actions))
	{
		/* port: the controls of a local game's bots this tick
		(port/linux/game/bots.c), in place of what their queues held */
		bots_update_actions(actions);
		data_iterator_new(&iterator, player_data);
		while (player = data_iterator_next(&iterator))
		{
			action_index = (short)iterator.datum_index;
			action = &actions[action_index];
			match_assert(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x256,
				action_index>=0 && action_index<NETWORK_GAME_MAXIMUM_PLAYER_COUNT);
			match_assert_valid_real(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x25B,
				action->desired_facing.pitch);
			match_assert_valid_real(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x25C,
				action->desired_facing.yaw);
			match_vassert(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x25D,
				valid_real_vector2d(&action->throttle),
				csprintf(
					temporary,
					"%s: assert_valid_real_vector2d(%f, %f)",
					"&action->throttle",
					action->throttle.i,
					action->throttle.j));
			match_assert_valid_real(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x25E,
				action->primary_trigger);
			match_assert(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x260,
				(NONE == action->desired_weapon_index) ||
				((action->desired_weapon_index >= 0) &&
				(action->desired_weapon_index <= MAXIMUM_WEAPONS_PER_UNIT)));
			/* port: MCC's grenade types go beyond the legacy table's */
			if (!mcc_player_choice_supported(action->desired_grenade_index))
			match_assert(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x261,
				(NONE == action->desired_grenade_index) ||
				((action->desired_grenade_index >= 0) &&
				(action->desired_grenade_index <= NUMBER_OF_UNIT_GRENADE_TYPES)));
			match_assert(
				"c:\\halo\\SOURCE\\game\\players.c",
				0x262,
				(NONE == action->desired_zoom_level) || ((action->desired_zoom_level >= 0)));

			if (player->unit_index == NONE && !game_in_editor())
			{
				if (game_engine_running())
				{
					/* (a client of the distributed netcode's players take the units
					the host spawns them with, network_player_attach_unit) */
					if (
						!network_game_distributed_client() &&
						game_engine_should_spawn_player(iterator.datum_index))
					{
						game_engine_prespawn_player_update(iterator.datum_index);
						player_spawn(iterator.datum_index);
						if (player->unit_index != NONE)
							game_engine_postspawn_player_update(iterator.datum_index);
						else
							player->respawn_timer = 1;
					}
					else if (network_game_distributed_client())
						game_engine_client_respawn_countdown(iterator.datum_index);
				}
				/* port: in co-op only the host spawns players; clients get their units
				from the network. One who quit doesn't come back. */
				else if (!main_menu_is_active() && !network_game_distributed_client() && !player->quit_out_of_game)
				{
					if (player->statistics.deaths == 0)
					{
						/* port: in network co-op the first player spawns at the map's
						start; everyone else, late joiners included, spawns beside a
						player already in the game once nothing holds them back
						(players_coop_may_spawn). A large game whose teammates are
						not spawnable (a fight, or standing where the BSP has no
						cluster) waits out COOP_RESPAWN_FALLBACK_TICKS and then
						uses that group, the same rule as a death */
						if (game_connection() != _game_connection_network_server)
							player_spawn(iterator.datum_index);
						else if (players_coop_may_spawn())
						{
							player_spawn(iterator.datum_index);
							player_place_beside_teammate(iterator.datum_index);
						}
						else if (players_coop_use_majority() && !cinematic_in_progress() &&
							players_checkpoint.valid)
						{
							players_respawn_network_coop(TRUE);
						}
					}
					else if (!players_globals->all_dead)
						main_respawn(players_globals->respawn_failed);
				}
			}

			if (player->unit_index != NONE && unit_controllable(player->unit_index))
			{
				unit = unit_get(player->unit_index);
				if (!players_globals->input_disabled)
				{
					network_player_log_idle_action(iterator.datum_index, action->control_flags);
					/* port: not for the keyboard's action key, which only acts
					(units.h, UNIT_CONTROL_PORT_ACTION_ONLY_BIT) */
					if (TEST_FLAG(action->control_flags, _unit_control_action_bit) &&
						unit->object.parent_object_index == NONE &&
						!player_handle_action(iterator.datum_index) &&
						!TEST_FLAG(action->control_flags, UNIT_CONTROL_PORT_ACTION_ONLY_BIT))
					{
						SET_FLAG(action->control_flags, _unit_control_weapon_reload_bit, TRUE);
					}

					if (TEST_FLAG(action->control_flags, _unit_control_swap_weapons_bit) &&
						unit->object.parent_object_index == NONE)
					{
						if (!player->swapped_weapons)
							player->swapped_weapons = player_handle_weapon_swap(iterator.datum_index);
					}
					else
					{
						player->swapped_weapons = FALSE;
					}

					if (TEST_FLAG(action->control_flags, _unit_control_use_equipment_bit) &&
						unit->unit.equipment_object_index != NONE)
					{
						player_handle_powerup_equipment(
							iterator.datum_index,
							unit->unit.equipment_object_index);
						unit_delete_current_equipment(player->unit_index);
					}

					weapon_index = unit_inventory_get_weapon(
						player->unit_index,
						unit_get(player->unit_index)->unit.current_weapon_index);
					if (weapon_index != NONE && weapon_must_be_readied(weapon_index))
					{
						/* port: (an Infection zombie keeps its skull: infection.c) */
						if ((TEST_FLAG(action->control_flags, _unit_control_weapon_primary_trigger_bit) ||
							TEST_FLAG(action->control_flags, _unit_control_weapon_secondary_trigger_bit)) &&
							infection_allow_weapon_drop(player->unit_index, weapon_index))
						{
							unit_drop_current_weapon(player->unit_index, TRUE);
						}
						action->desired_weapon_index = unit->unit.current_weapon_index;
					}

					control_data.control_flags =
						(word)(action->control_flags & ~FLAG(UNIT_CONTROL_PORT_ACTION_ONLY_BIT));
					player_aiming_vector_from_facing(
						iterator.datum_index,
						&control_data.aiming_vector,
						&action->desired_facing);
					control_data.facing_vector =
						control_data.looking_vector = control_data.aiming_vector;
					control_data.throttle.i = action->throttle.i;
					control_data.throttle.j = action->throttle.j;
					control_data.throttle.k = 0.f;
					control_data.primary_trigger = action->primary_trigger;
					control_data.animation_state = _unit_animation_state_in_combat;
					control_data.weapon_index = action->desired_weapon_index;
					control_data.grenade_index = action->desired_grenade_index;
					control_data.zoom_level = action->desired_zoom_level;
					control_data.aiming_speed = 0;

					match_assert(
						"c:\\halo\\SOURCE\\game\\players.c",
						0x2E3,
						(NONE == control_data.weapon_index) ||
						((control_data.weapon_index >= 0) &&
						(control_data.weapon_index <= MAXIMUM_WEAPONS_PER_UNIT)));
					/* port: MCC's grenade types go beyond the legacy table's */
					if (!mcc_player_choice_supported(control_data.grenade_index))
					match_assert(
						"c:\\halo\\SOURCE\\game\\players.c",
						0x2E4,
						(NONE == control_data.grenade_index) ||
						((control_data.grenade_index >= 0) &&
						(control_data.grenade_index <= NUMBER_OF_UNIT_GRENADE_TYPES)));
					match_assert(
						"c:\\halo\\SOURCE\\game\\players.c",
						0x2E5,
						(NONE == control_data.zoom_level) || ((control_data.zoom_level >= 0)));
					unit_control(player->unit_index, &control_data);
				}
				else if (unit->unit.swarm_actor_index == NONE &&
					unit->unit.actor_index == NONE)
				{
					struct unit_control_data inhibited_control_data;

					inhibited_control_data.animation_state = _unit_animation_state_in_combat;
					inhibited_control_data.aiming_speed = 0;
					inhibited_control_data.control_flags = 0;
					inhibited_control_data.weapon_index = NONE;
					inhibited_control_data.grenade_index = NONE;
					inhibited_control_data.zoom_level = NONE;
					inhibited_control_data.throttle = *global_zero_vector3d;
					inhibited_control_data.facing_vector = unit->unit.desired_facing_vector;
					inhibited_control_data.aiming_vector = unit->unit.desired_aiming_vector;
					inhibited_control_data.primary_trigger = 0.f;
					inhibited_control_data.looking_vector = unit->unit.desired_looking_vector;
					unit_control(player->unit_index, &inhibited_control_data);
				}
			}
		}

		players_compute_combined_pvs(players_globals->combined_pvs_local, TRUE);
		players_compute_combined_pvs(players_globals->combined_pvs, FALSE);
		players_globals->local_player_count = (short)players_compute_local_player_count();
	}
	else
	{
		display_assert(NULL, "c:\\halo\\SOURCE\\game\\players.c", 0x30B, TRUE);
		system_exit(-1);
	}

	profile_exit(PLAYERS_UPDATE_BEFORE_GAME_PROFILE);

	return;
}

/* the telefrag message to a local player (port: its own function, which a
client of the distributed netcode calls with the host's telefrag kill,
port/linux/game/network_damage.c) */
void players_show_telefragged(
	long player_index)
{
	struct player_datum *player = player_get(player_index);
	long message_list_index;

	if (player->local_player_index == NONE)
		return;
	message_list_index = tag_loaded(
		UNICODE_STRING_LIST_TAG,
		"ui\\multiplayer_game_text");
	hud_print_message(
		player->local_player_index,
		message_list_index != NONE
			? unicode_string_list_get_string(
				message_list_index,
				MULTIPLAYER_GAME_TEXT_YOU_WERE_TELEFRAGGED)
			: L"");

	return;
}

void players_update_after_game(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	struct unit_datum *unit;
	struct object_datum *root_object;
	struct scenario *scenario;
	struct scenario_bsp_switch_trigger_volume *bsp_switch_trigger_volume;
	long telefrag_ticks;
	long root_object_index;
	short bsp_switch_trigger_volume_index;

	profile_enter(PLAYERS_UPDATE_AFTER_GAME_PROFILE);

	if (players_globals->double_speed_ticks > 0)
	{
		players_globals->double_speed_ticks--;
		if (players_globals->double_speed_ticks == 0)
			game_set_players_are_double_speed(FALSE);
	}
	if (players_coop_state.structure_bsp_index != global_structure_bsp_index)
	{
		players_coop_state.structure_bsp_index = global_structure_bsp_index;
		players_coop_state.bsp_switch_time = game_time_get();
		/* port: a script's switch (this tick's hs_update) strands its players
		before this tick's frame: they are moved now, not a tick later */
		players_coop_rescue_stranded();
	}
	/* (a dedicated server's clients are told how many more players a zone
	needs by the server instead: players_coop_bsp_switch_majority) */
	if (network_coop_active() && network_game_distributed_client() && !network_coop_host_dedicated())
		players_coop_show_host_wait();

	data_iterator_new(&iterator, player_data);
	while (player = data_iterator_next(&iterator))
	{
		if (!player->is_blocking_teleporter)
		{
			if (player->telefrag_timeout > 0)
				player->telefrag_timeout--;
		}
		else
		{
			telefrag_ticks = player->telefrag_timeout;
			if (telefrag_ticks >= 90)
			{
				/* a client's view of who blocks is a latency late: the
				host's kill arrives with its damage events, and its message
				with it (players_show_telefragged) */
				if (network_game_distributed_client())
					player_telefrag_effect_stop(iterator.datum_index);
				else if (player->unit_index != NONE)
				{
					unit = unit_get(player->unit_index);
					if (!TEST_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit))
					{
						players_show_telefragged(iterator.datum_index);
						player_telefrag_effect_stop(iterator.datum_index);
						unit_kill(player->unit_index);
					}
				}
			}
			else
			{
				player_telefrag_effect_start(
					iterator.datum_index,
					(real)telefrag_ticks * (1.f / 90.f));
			}
		}

		player->is_blocking_teleporter = FALSE;
		if (player->unit_index != NONE)
			player_update_powerups(iterator.datum_index);

		if (player->unit_index != NONE)
		{
			root_object_index = object_get_ultimate_parent(player->unit_index);
			root_object = object_get(root_object_index);
			/* port: a dedicated co-op server's player standing in a zone
			while the cooldown runs is told when it opens */
			if (network_coop_active() && network_coop_bsp_switch_majority() && !players_coop_bsp_switch_ready() &&
				game_time_get() - players_coop_state.bsp_switch_time >= COOP_BSP_SWITCH_SETTLE_TICKS &&
				players_coop_bsp_switch_trigger(player->unit_index) != NONE)
			{
				long left = network_coop_bsp_switch_cooldown_ticks() - (game_time_get() - players_coop_state.bsp_switch_time);

				if (left > 0)
					network_coop_tell_bsp_switch_waiting(iterator.datum_index, 0, 0,
						(left + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND);
			}
			/* port: a co-op client only switches BSP when the host does
			(network_distributed.c), and the host not again until everyone
			has the new one */
			if (!TEST_FLAG(root_object->object.flags, _object_outside_of_map_bit) &&
				!(network_coop_active() && (network_game_distributed_client() || !players_coop_bsp_switch_ready())))
			{
				scenario = global_scenario_get();
				for (bsp_switch_trigger_volume_index = 0;
					bsp_switch_trigger_volume_index < scenario->bsp_switch_trigger_volumes.count;
					bsp_switch_trigger_volume_index++)
				{
					bsp_switch_trigger_volume = TAG_BLOCK_GET_ELEMENT(
						&scenario->bsp_switch_trigger_volumes,
						bsp_switch_trigger_volume_index,
						struct scenario_bsp_switch_trigger_volume);
					if (bsp_switch_trigger_volume->source_structure_bsp_index ==
						global_structure_bsp_index &&
						scenario_trigger_volume_test_object(
							bsp_switch_trigger_volume->trigger_volume_index,
							player->unit_index) &&
						(!network_coop_active() ||
							players_coop_bsp_switch_allowed(player->unit_index, bsp_switch_trigger_volume_index)))
					{
						if (players_globals->local_player_triggered_switch !=
							_local_player_triggered_switch_none &&
							players_globals->local_player_triggered_switch !=
							player->local_player_index)
						{
							error(
								2,
								"!!!WARNING!!! teleported player triggering a bsp switch!!!");
						}

						players_globals->bsp_check_recursive_switch_ticks = 0;
						players_globals->local_player_triggered_switch =
							player->local_player_index;
						players_globals->pending_teleport_starting_location_index =
							bsp_switch_trigger_volume_index;
						main_switch_structure_bsp(
							bsp_switch_trigger_volume->destination_structure_bsp_index);
						players_coop_state.bsp_switch_time = game_time_get();
					}
				}
			}
		}

		player_reset_action_result(iterator.datum_index);
		player_examine_nearby_objects(iterator.datum_index);
	}

	if (players_globals->local_player_triggered_switch !=
		_local_player_triggered_switch_none)
	{
		players_globals->bsp_check_recursive_switch_ticks++;
		if (players_globals->bsp_check_recursive_switch_ticks > 0xC)
		{
			players_globals->local_player_triggered_switch =
				_local_player_triggered_switch_none;
			players_globals->bsp_check_recursive_switch_ticks = 0;
		}
	}

	if (players_globals->all_dead)
	{
		if (!game_engine_running() && !players_lost_map_started && !network_game_distributed_client())
		{
			main_lost_map();
			players_lost_map_started = TRUE;
		}
	}
	else if (players_lost_map_started)
	{
		players_lost_map_started = FALSE;
	}

	profile_exit(PLAYERS_UPDATE_AFTER_GAME_PROFILE);

	return;
}

/* port: a character of a player's name as the host's ban command reads it
(typed in ASCII): itself in ASCII, a Latin letter with a mark its plain
letter (an English keyboard has no "é"), else "?" */
char player_name_character_ascii(
	wchar_t character)
{
	static char const latin[] =
		"AAAAAAACEEEEIIIIDNOOOOO?OUUUUYTs"
		"aaaaaaaceeeeiiiidnooooo?ouuuuyty"
		"AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
		"lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
	unsigned short code = (unsigned short)character;

	if (code >= 0x20 && code < 0x7F)
		return (char)code;
	if (code >= 0xC0 && code < 0x180)
		return latin[code - 0xC0];
	return '?';
}

/* port: a player's name kept to what draws as one line of text: Unicode's
spaces made plain ones; control characters, ones that draw as nothing
(zero-width spaces and joiners, direction marks, the Hangul fillers, the
Braille blank, variation selectors, the soft hyphen), lone surrogates,
non-characters and "|" (the game's text's own marks) left out; its spaces
before and after dropped. TRUE if what is left has a character the host's
ban command (typed in ASCII) can name it by: a visible one of ASCII, or a
Latin letter with a mark (player_name_character_ascii). */
boolean player_name_clean(
	wchar_t *name,
	long count)
{
	long read;
	long written = 0;
	boolean visible = FALSE;

	name[count - 1] = 0;
	for (read = 0; read < count && name[read]; read++)
	{
		unsigned short character = (unsigned short)name[read];

		if (character == 0xA0 || character == 0x1680 || (character >= 0x2000 && character <= 0x200A) ||
			character == 0x202F || character == 0x205F || character == 0x3000)
		{
			character = ' ';
		}
		if (character < 0x20 || (character >= 0x7F && character <= 0x9F) || character == 0xAD ||
			character == 0x34F || character == 0x115F || character == 0x1160 || character == 0x17B4 ||
			character == 0x17B5 || (character >= 0x180B && character <= 0x180E) ||
			(character >= 0x200B && character <= 0x200F) || (character >= 0x2028 && character <= 0x202E) ||
			(character >= 0x2060 && character <= 0x206F) || character == 0x2800 || character == 0x3164 ||
			(character >= 0xD800 && character <= 0xDFFF) || (character >= 0xFE00 && character <= 0xFE0F) ||
			character == 0xFEFF || character == 0xFFA0 || character >= 0xFFF0 || character == '|' ||
			(character == ' ' && written == 0))
		{
			continue;
		}
		if (character != ' ' && player_name_character_ascii((wchar_t)character) != '?')
			visible = TRUE;
		name[written++] = (wchar_t)character;
	}
	while (written > 0 && name[written - 1] == ' ')
		written--;
	name[written] = 0;

	return visible;
}

/* port: whether a name is one player_name_clean leaves as it is, with a
character the ban command can name it by */
boolean player_name_valid(
	wchar_t const *name,
	long count)
{
	wchar_t cleaned[32];
	long index;

	if (count > NUMBEROF(cleaned))
		count = NUMBEROF(cleaned);
	for (index = 0; index < count; index++)
		cleaned[index] = name[index];
	if (!player_name_clean(cleaned, count))
		return FALSE;
	for (index = 0; index < count && (cleaned[index] || name[index]); index++)
	{
		if (cleaned[index] != name[index])
			return FALSE;
	}

	return TRUE;
}

/* ---------- private code */
