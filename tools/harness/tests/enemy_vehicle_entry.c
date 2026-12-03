/* The multiplayer rule and the engine's seat check, with one occupied seat. */
#include "harness.h"
#include "enums.inc"

#define SET_FLAG(f, b, v) ((v) ? ((f) |= FLAG(b)) : ((f) &= ~FLAG(b)))

struct game_variant { short game_engine_index; struct { unsigned long flags; } universal_variant; };
struct network_game { struct game_variant variant; byte cooperative_flags; };
struct object_data { short type, owner_team_index; long first_child_object_index, next_object_index; };
struct object_datum { struct object_data object; };
struct unit_datum { struct object_data object; struct { short player_index, parent_seat_index; } unit; };
enum { player, vehicle, occupant };

static struct unit_datum units[] = {
	{{_object_type_biped, 0, NONE, NONE}, {0, NONE}},
	{{_object_type_vehicle, 1, occupant, NONE}, {NONE, NONE}},
	{{_object_type_biped, 1, NONE, NONE}, {1, 0}},
};
static struct network_game game;
static struct game_variant local_variant;
static short connection = _game_connection_local;
static boolean dedicated, override_gametype, server_setting, editor, campaign;

static struct unit_datum *unit_get(long index) { return &units[index]; }
static struct object_datum *object_get(long index)
{
	static struct object_datum object;

	object.object = unit_get(index)->object;
	return &object;
}
static boolean game_team_is_enemy(short team, short other) { return team != other; }
static short game_connection(void) { return connection; }
static boolean game_engine_running(void) { return !campaign; }
static boolean game_in_editor(void) { return editor; }
static int halo_server_mode(void) { return dedicated; }
static struct game_variant *game_engine_get_variant(void) { return &local_variant; }
static struct network_game *network_game_get_game(void) { return &game; }
static int config_boolean(const char *name)
{
	if (!strcmp(name, "server.enemy_vehicle_entry_override_gametype"))
		return override_gametype;
	CHECK(!strcmp(name, "server.enemy_vehicle_entry"), "unknown setting %s", name);
	return server_setting;
}

#include "under_test.inc"

int main(void)
{
	const unsigned int variant_bit = FLAG(_game_variant_enemy_vehicle_entry_bit);
	const unsigned int riding_bit = FLAG(_network_game_cooperative_vehicle_riding_bit);
	long seated = NONE;

	CHECK(!unit_can_enter_seat(player, vehicle, 1, NULL), "stock gametype allowed boarding");
	local_variant.universal_variant.flags = variant_bit;
	CHECK(unit_can_enter_seat(player, vehicle, 1, &seated) && seated == NONE, "empty seat was refused");
	CHECK(!unit_can_enter_seat(player, vehicle, 0, &seated) && seated == occupant, "occupied seat was accepted");
	units[vehicle].object.type = _object_type_biped;
	CHECK(!unit_can_enter_seat(player, vehicle, 1, NULL), "enemy biped seat was opened");
	units[vehicle].object.type = _object_type_vehicle;
	units[occupant].object.owner_team_index = 0;
	local_variant.universal_variant.flags = 0;
	CHECK(unit_can_enter_seat(player, vehicle, 1, NULL), "friendly seat was refused");
	units[occupant].object.owner_team_index = 1;

	game.variant.game_engine_index = game_engine_slayer;
	game.variant.universal_variant.flags = variant_bit;
	game.cooperative_flags = riding_bit;
	override_gametype = TRUE;
	connection = _game_connection_network_server;
	network_game_port_enemy_vehicle_entry_start(&game);
	CHECK(unit_can_enter_seat(player, vehicle, 1, NULL), "listen host did not use its gametype");
	dedicated = TRUE;
	network_game_port_enemy_vehicle_entry_start(&game);
	CHECK(game.cooperative_flags == riding_bit, "dedicated override failed to clear the rule or kept the wrong flags");
	CHECK(game.variant.universal_variant.flags == variant_bit, "dedicated override changed the gametype");
	connection = _game_connection_network_client;
	local_variant.universal_variant.flags = variant_bit;
	CHECK(!unit_can_enter_seat(player, vehicle, 1, NULL), "client used its local rule");
	connection = _game_connection_network_server;
	local_variant.universal_variant.flags = 0;
	game.variant.universal_variant.flags = 0;
	server_setting = TRUE;
	network_game_port_enemy_vehicle_entry_start(&game);
	CHECK(unit_can_enter_seat(player, vehicle, 1, NULL), "dedicated override could not enable the rule");

	connection = _game_connection_network_client;
	server_setting = FALSE;
	CHECK(unit_can_enter_seat(player, vehicle, 1, NULL), "client ignored the received rule");
	connection = _game_connection_film_playback;
	CHECK(!network_game_port_enemy_vehicle_entry(), "playback used the multiplayer rule");
	connection = _game_connection_local;
	local_variant.universal_variant.flags = variant_bit;
	editor = TRUE;
	CHECK(!network_game_port_enemy_vehicle_entry(), "editor used the multiplayer rule");
	editor = FALSE;
	campaign = TRUE;
	CHECK(!network_game_port_enemy_vehicle_entry(), "campaign used the multiplayer rule");
	game.variant.game_engine_index = game_engine_none;
	server_setting = TRUE;
	network_game_port_enemy_vehicle_entry_start(&game);
	CHECK(game.cooperative_flags == riding_bit, "co-op inherited the rule");
	return 0;
}
