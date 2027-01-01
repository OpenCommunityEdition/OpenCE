/*
PLAYER_PRESENCE.C

Exercise the host's roster with a local player, a joining machine and a
second client that records the host's notices.
*/

#include "harness.h"
#include <wchar.h>

#define MAXIMUM_NETWORK_MACHINE_COUNT 4
#define NETWORK_GAME_MACHINE_SLOTS 4
#define MAXIMUM_NETWORK_PLAYER_COUNT 8
#define NETWORK_GAME_PLAYER_SLOTS 8
#define MAXIMUM_LOCAL_PLAYERS 4
#define NUMBER_OF_MULTIPLAYER_TEAMS 2
#define NETWORK_PLAYER_NAME_LENGTH 12
#define NETWORK_GAME_SERVER_NAME_TEXT_SIZE 16
#define TICKS_PER_SECOND 30
#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define VALID_INDEX(i,n) ((i) >= 0 && (i) < (n))
#define SET_FLAG(flags,bit,on) ((flags) = (on) ? (flags) | FLAG(bit) : (flags) & ~FLAG(bit))
#define network_event(...) ((void)0)
#define error(...) ((void)0)
#define match_vassert(...) ((void)0)
enum { _network_game_server_state_pregame, _network_game_server_state_ingame, _network_game_server_state_postgame };
enum { _network_client_machine_started_late_bit, _network_client_machine_level_loaded_bit };
struct network_player { long machine_index, controller_index, team_index, player_list_index, primary_color_index; wchar_t name[12]; };
struct network_machine { long machine_index; };
struct network_game {
	struct network_player players[8];
	struct network_machine machines[4];
	long player_count, machine_count;
	struct { boolean game_objects_loaded; } local_data;
};
struct network_game_server_client_machine { long machine_index, flags, last_heard_time; };
struct network_game_server {
	struct network_game game;
	struct network_game_server_client_machine client_machines[4];
	long state, next_update_number, time_of_first_client_loading_completion;
	boolean bot_players[MAXIMUM_NETWORK_PLAYER_COUNT];
};
struct message_server_remove_player_ingame { struct network_player player; long reason; };
static struct network_game_server host;
static struct network_player late_joiner_players[4][8];
static long network_game_server_frequent_updates_until[4], notices[4];
static char last_notice[64];
static boolean connected = TRUE;
static struct network_game_server *global_network_game_server_get(void) { return &host; }
static boolean network_game_is_splitscreen_local(void) { return FALSE; }
static long network_game_client_get_local_machine_index(void) { return 0; }
static char player_name_character_ascii(wchar_t c) { return (char)c; }
static short distributed_client_machines(long *out, short size)
{
	out[0] = 2;
	if (!connected) return 1;
	out[1] = 1;
	return 2;
}
static boolean network_game_add_player(struct network_game *game, struct network_player *p)
{
	p->player_list_index = game->player_count++;
	game->players[p->player_list_index] = *p;
	return TRUE;
}
#define player_name_is_unique(server,name) TRUE
#define get_unique_random_name(server,player) abort()
#define get_unique_random_color(server,player) abort()
#define network_machine_is_valid(machine) ((machine)->machine_index >= 0)
#define network_game_invalidate_machine(game,i) ((game)->machines[i].machine_index = NONE)
#define network_game_server_player_among(player,players,count) TRUE
#define game_time_get() 0
#define system_milliseconds() 1000UL
#define create_network_game_message(type,packet,size) ((void)(packet), NULL)
#define network_game_server_send_message_to_client_machine(...) ((void)0)
#define network_game_server_client_machine_is_joined_to_game(server,machine) TRUE
#define network_game_server_client_machine_heard(server,machine) ((void)0)
#define network_game_server_remove_players_gone_while_loading(server) ((void)0)
#define global_network_game_client_get() NULL
#define network_game_client_get_game(client) (&host.game)
#define mcc_load_network_disconnect() ((void)0)
#define CHAT_NAME_SIZE 12
#define CHAT_TEXT_SIZE 64
#define CHAT_MAXIMUM_LINES 4
#define CHAT_LINE_MILLISECONDS 10000
#define _chat_color_notice 2
struct player_datum { char name[12]; };
struct chat_line { char text[64]; unsigned long time; short color; };
static struct chat_line chat_lines[4];
static short chat_newest_line, chat_line_count;
static boolean shown;
#define chat_network_game() TRUE
#define chat_shown() shown
#define chat_player_name_ascii(player,out) strcpy(out, (player)->name)
#define csstrcmp strcmp
#define csstrlen strlen
#define csstrncpy strncpy
#define csmemset memset
#define MAXIMUM_CHAT_MACHINES MAXIMUM_NETWORK_MACHINE_COUNT
struct distributed_message_header { long unused; };
#include "packet.inc"
enum { _distributed_message_chat_down, _game_connection_network_client };
static long viewing_machine, terminal_lines;
#define game_connection() _game_connection_network_client
#define distributed_player_to_byte(index) ((byte)(index))
#define distributed_player_from_byte(index) NONE
#define chat_add_line(...) abort()
#define terminal_printf(color,format,text) ((void)(text), terminal_lines++)
static void chat_add_notice(const char *text)
{
	notices[viewing_machine]++;
	snprintf(last_notice, sizeof(last_notice), "%s", text);
	chat_lines[0].color = _chat_color_notice;
	snprintf(chat_lines[0].text, sizeof(chat_lines[0].text), "%s", text);
	chat_line_count = 1;
}
void network_chat_handle_down(const void *entries, boolean from_stream);
static void distributed_send_to_machine_reliably(long machine, void *data, byte type, short count, unsigned short size)
{
	struct chat_message *message = data;
	CHECK(type == _distributed_message_chat_down && count == 1 && size == sizeof(*message), "wrong notice packet");
	viewing_machine = machine;
	network_chat_handle_down(&message->line, TRUE);
	viewing_machine = 0;
}

typedef unsigned short word;
struct transport_address { long address; };
struct network_join_parameters { long controller; };
struct network_advertised_game { long platform; };
struct network_game_client {
	struct network_advertised_game available_games[2];
	struct network_join_parameters join_parameters;
	boolean join_in_progress;
	long connect_process, connection_attempt_time, state;
	void *connection;
};
static struct { word version; byte flags; } network_game_client_advertised_versions[2];
static boolean network_game_client_joining_with_link;
static boolean network_game_client_join_dedicated;
static word network_game_client_join_version;
#define MAXIMUM_NETWORK_ADVERTISED_GAMES 2
#include "../../../port/linux/include/halo_port_limits.h"
#define player_link_join_reset() ((void)0)
#define csmemcpy memcpy
#define network_connection_connect(connection,address,flags) TRUE
#define network_connection_keep_alive(connection) ((void)0)
#define _network_game_client_state_joining 1
#define display_error_when_main_menu_loaded(code) ((void)0)
static int halo_server_mode(void) { return 0; }
static void server_director_machines_loaded(void) {}
#include "under_test.inc"

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct network_game_server_client_machine *machine = &host.client_machines[1];
	struct network_player alice = {1, 0, 0, 0, 0, L"Alice"};
	long i;
	CASE("link-retry")
	{
		struct network_game_client client = {0};
		struct network_advertised_game direct = {0};
		struct network_join_parameters parameters = {0};
		struct transport_address address = {0};
		word versions[] = {43, 44, 45, 46};
		for (i = 0; i < (long)NUMBEROF(versions); i++)
		{
			network_game_client_advertised_versions[0].version = versions[i];
			network_game_client_advertised_versions[0].flags = HALO_PORT_ADVERTISED_DEDICATED_FLAG;
			network_game_client_joining_with_link = FALSE;
			network_game_client_initiate_join_game(&client, &client.available_games[0], &parameters, &address);
			network_game_client_joining_with_link = TRUE;
			network_game_client_initiate_join_game(&client, &direct, &parameters, &address);
			CHECK(network_game_client_join_version == versions[i], "retry lost advertised version");
			CHECK(network_game_client_joined_dedicated(), "retry lost server type");
			network_game_client_advertised_versions[0].flags = HALO_PORT_ADVERTISED_CAPABILITIES_FLAG;
			network_game_client_joining_with_link = FALSE;
			network_game_client_initiate_join_game(&client, &client.available_games[0], &parameters, &address);
			CHECK(!network_game_client_joined_dedicated(), "carried dedicated flag to another game");
			network_game_client_advertised_versions[0].flags = 0;
			network_game_client_joining_with_link = TRUE;
			network_game_client_initiate_join_game(&client, &direct, &parameters, &address);
			CHECK(network_game_client_join_version == (versions[i] == 46 ?
				(46 | HALO_PORT_JOIN_FEATURES | HALO_PORT_JOIN_LOBBY) : (45 | HALO_PORT_JOIN_FEATURES)),
				"retry lost features");
			network_game_client_joining_with_link = FALSE;
			network_game_client_advertised_versions[0].flags = HALO_PORT_ADVERTISED_PREVIEW_FLAG;
			network_game_client_initiate_join_game(&client, &client.available_games[0], &parameters, &address);
			CHECK(network_game_client_join_version == versions[i], "extensions without capabilities flag");
			network_game_client_advertised_versions[0].flags |= HALO_PORT_ADVERTISED_CAPABILITIES_FLAG;
			network_game_client_initiate_join_game(&client, &client.available_games[0], &parameters, &address);
			network_game_client_joining_with_link = TRUE;
			network_game_client_initiate_join_game(&client, &direct, &parameters, &address);
			CHECK(network_game_client_join_version == (46 | HALO_PORT_JOIN_FEATURES | HALO_PORT_JOIN_LOBBY),
				"lost preview behind a compatible advertisement");
		}
		network_game_client_joining_with_link = FALSE;
		network_game_client_advertised_versions[0].flags = HALO_PORT_ADVERTISED_CAPABILITIES_FLAG |
			HALO_PORT_ADVERTISED_PREVIEW_FLAG | HALO_PORT_ADVERTISED_CUSTOM_EDITION_VEHICLES_FLAG;
		network_game_client_initiate_join_game(&client, &client.available_games[0], &parameters, &address);
		CHECK(network_game_client_join_version == (46 | HALO_PORT_JOIN_FEATURES | HALO_PORT_JOIN_LOBBY |
			HALO_PORT_JOIN_CUSTOM_EDITION_VEHICLES), "did not join for the host's Custom Edition vehicle rules");
		network_game_client_initiate_join_game(&client, &direct, &parameters, &address);
		CHECK(network_game_client_join_version == (46 | HALO_PORT_JOIN_FEATURES | HALO_PORT_JOIN_LOBBY |
			HALO_PORT_JOIN_CUSTOM_EDITION_VEHICLES), "local host without advertisement lost features");
		return 0;
	}
	for (i = 0; i < 8; i++)
	{
		network_game_invalidate_player(&host.game.players[i]);
		network_game_invalidate_player(&late_joiner_players[1][i]);
	}
	host.game.machines[1].machine_index = machine->machine_index = 1;
	machine->flags = FLAG(_network_client_machine_started_late_bit);
	host.state = _network_game_server_state_ingame;
	CASE("hidden-notices")
	{
		struct player_datum player = {"Alice"};
		shown = FALSE;
		network_game_server_add_player_to_game(&host, machine, &alice);
		network_game_server_late_joiner_loaded(&host, machine);
		network_game_remove_machine(&host.game, &host.game.machines[1]);
		CHECK(notices[0] == 2 && notices[2] == 2 && !terminal_lines, "routine notice reached the terminal");
		CHECK(!network_chat_shows_player_leave(&player), "hidden chat suppressed the HUD quit");
		network_chat_host_notice("Server restarting");
		CHECK(terminal_lines == 1, "important host notice lost its fallback");
		return 0;
	}
	CASE("map-change")
	{
		host.state = _network_game_server_state_pregame;
		network_game_server_add_player_to_game(&host, machine, &alice);
		SET_FLAG(machine->flags, _network_client_machine_level_loaded_bit, TRUE);
		network_game_server_all_machines_have_loaded(&host);
		host.state = _network_game_server_state_postgame;
		network_game_server_late_joiner_loaded(&host, machine);
		host.state = _network_game_server_state_pregame;
		network_game_server_all_machines_have_loaded(&host);
		CHECK(!notices[0] && !notices[2], "replayed the starting roster");
		return 0;
	}
	CASE("hud-quit")
	{
		struct player_datum player = {"Alice"};
		shown = TRUE;
		CHECK(!network_chat_shows_player_leave(&player), "suppressed a legacy host's quit");
		strcpy(chat_lines[0].text, "Alice left the game");
		chat_line_count = 1;
		CHECK(!network_chat_shows_player_leave(&player), "accepted player chat as a notice");
		chat_lines[0].color = _chat_color_notice;
		CHECK(network_chat_shows_player_leave(&player), "duplicate HUD quit");
		shown = FALSE;
		CHECK(!network_chat_shows_player_leave(&player), "hidden chat suppressed HUD quit");
		return 0;
	}
	network_game_server_add_player_to_game(&host, machine, &alice);
	CHECK(!notices[0] && !notices[2], "announced before the load completed");
	CASE("cancelled-load")
	{
		network_game_remove_machine(&host.game, &host.game.machines[1]);
		CHECK(!host.game.player_count && !notices[0] && !notices[2], "announced cancelled load");
		return 0;
	}
	network_game_server_late_joiner_loaded(&host, machine);
	network_game_server_late_joiner_loaded(&host, machine);
	CHECK(notices[0] == 1 && !notices[1] && notices[2] == 1 && !strcmp(last_notice, "Alice joined the game"),
		"expected one join for each other machine");
	CASE("late-join") return 0;
	CASE("extra-player")
	{
		struct network_player bob = {1, 1, 0, 0, 0, L"Bob"};
		network_game_server_add_player_to_game(&host, machine, &bob);
		CHECK(notices[2] == 2 && !strcmp(last_notice, "Bob joined the game"), "missing split-screen join");
		bob.name[0] = L'X';
		network_game_remove_player(&host.game, &bob);
		CHECK(notices[1] == 1 && notices[2] == 3 && !strcmp(last_notice, "Bob left the game"),
			"the remaining players should see the host's name for the departing player");
		return 0;
	}
	CASE("disconnect")
	{
		connected = FALSE;
		network_game_remove_machine(&host.game, &host.game.machines[1]);
		network_game_remove_player(&host.game, &alice);
		CHECK(notices[0] == 2 && !notices[1] && notices[2] == 2 && !strcmp(last_notice, "Alice left the game"),
			"expected one departure with the roster name");
		return 0;
	}
	return 1;
}
