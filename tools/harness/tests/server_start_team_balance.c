/*
SERVER_START_TEAM_BALANCE.C (test)

The teams a team game starts with when players are held for a map download
(source/networking/network_server_manager.c). The lobby keeps the teams
within a player of each other (the gametype's auto team balance), but a
machine still downloading the map is left out of the start and its players
are held (network_game_server_hold_map_fetcher_players). When the held were
most of one team, the game started with that team almost empty: on a
dedicated server, four of ten players downloading Frycook left the six who
started on one team. The players who start are now evened as the lobby's
are, before the settings go out; with nobody held, or with the balance off,
the teams are as the lobby had them.
test_server_start_team_balance.py takes the constants (config.inc) and the
code (under_test.inc).
*/

#include "harness.h"

#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#define ABS(x) ((x) < 0 ? -(x) : (x))
#define csmemcpy memcpy
#define csmemset memset
#define NETWORK_SERVER_MANAGER_FILE "server"

#include "config.inc"

struct network_player
{
	signed char machine_index;
	signed char controller_index;
	signed char player_list_index;
	signed char team_index;
};

struct network_game
{
	struct { struct { boolean teams; } universal_variant; } variant;
	struct { boolean auto_team_balance; } variant_options;
	short player_count;
	struct network_player players[MAXIMUM_NETWORK_PLAYER_COUNT];
};

struct network_connection { int unused; };
struct network_message { int unused; };

struct network_game_server_client_machine
{
	struct network_connection *connection;
	short machine_index;
	unsigned long flags;
};

struct network_game_server
{
	boolean sent_start_game_message;
	long next_update_number;
	struct network_game game;
	struct network_game_server_client_machine client_machines[MAXIMUM_NETWORK_MACHINE_COUNT];
};

struct message_server_begin_game { long unused; };
enum { _message_server_begin_game };

static struct network_game_server server;
static struct network_connection connection;
static boolean network_game_server_map_pending[MAXIMUM_NETWORK_MACHINE_COUNT];
static struct network_player network_game_server_held_players[MAXIMUM_NETWORK_PLAYER_COUNT];
static long network_game_server_held_player_count;
static struct network_player network_game_server_start_players[MAXIMUM_NETWORK_PLAYER_COUNT];

/* the machines that need the map (port/linux/game/map_share.c, mcc_share.c) */
static boolean needs_map[MAXIMUM_NETWORK_MACHINE_COUNT];
static boolean map_share_machine_needs_map(long machine_index)
{
	return VALID_INDEX(machine_index, MAXIMUM_NETWORK_MACHINE_COUNT) && needs_map[machine_index];
}

static void network_event(char const *text, ...) { (void)text; }
/* (a player's game: a dedicated server's loading times are not logged) */
static int halo_server_mode(void) { return 0; }
static void server_director_loading_started(void) { }
static int mcc_ui_network_map_pending(struct network_game_server *s) { (void)s; return 0; }
static void network_game_port_enemy_vehicle_entry_start(struct network_game *game) { (void)game; }
static void network_game_server_check_enemy_entry(struct network_game_server *s) { (void)s; }
static void network_game_server_custom_edition_vehicles_start(struct network_game_server *s) { (void)s; }
static void network_game_port_vehicle_riding_start(struct network_game *game) { (void)game; }
static void mcc_load_network_start(struct network_game *game) { (void)game; }

static boolean network_player_is_valid(struct network_player *player)
{
	return player->machine_index >= 0 && player->controller_index >= 0;
}

/* network_game_manager.c's, as they are for this */
static boolean network_game_remove_player(struct network_game *game, struct network_player *player)
{
	long index;

	for (index = 0; index < MAXIMUM_NETWORK_PLAYER_COUNT; index++)
	{
		struct network_player *slot = &game->players[index];

		if (network_player_is_valid(slot) && slot->machine_index == player->machine_index &&
			slot->controller_index == player->controller_index)
		{
			memset(slot, NONE, sizeof(*slot));
			game->player_count--;
			return TRUE;
		}
	}
	return FALSE;
}
static boolean network_game_add_player(struct network_game *game, struct network_player *player)
{
	long index;

	for (index = 0; index < MAXIMUM_NETWORK_PLAYER_COUNT; index++)
	{
		if (!network_player_is_valid(&game->players[index]))
		{
			game->players[index] = *player;
			game->player_count++;
			return TRUE;
		}
	}
	return FALSE;
}

static boolean network_game_server_client_machine_is_joined_to_game(struct network_game_server *s,
	struct network_game_server_client_machine *machine)
{
	(void)s;
	return machine->connection != NULL && machine->machine_index != NONE;
}

/* the settings the machines are sent: the teams as they go out */
static int settings_sent;
static struct network_player sent_players[MAXIMUM_NETWORK_PLAYER_COUNT];
static boolean network_game_server_send_game_settings_to_all_machines(struct network_game_server *s,
	struct network_game *game, long size)
{
	(void)s; (void)size;
	settings_sent++;
	memcpy(sent_players, game->players, sizeof(sent_players));
	return TRUE;
}
static struct network_message message;
static struct network_message *create_network_game_message(short type, void const *packet, long size)
{
	(void)type; (void)packet; (void)size;
	return &message;
}
static boolean network_game_server_send_message_to_client_machine(struct network_game_server *s,
	struct network_game_server_client_machine *machine, struct network_message *m)
{
	(void)s; (void)machine; (void)m;
	return TRUE;
}

#include "under_test.inc"

/* a lobby of `count` players, one a machine (machine 0 is the dedicated
server's own), on the teams given, with the gametype's teams and balance */
static void lobby(char const *teams, boolean balance)
{
	long index;

	memset(&server, 0, sizeof(server));
	memset(needs_map, 0, sizeof(needs_map));
	memset(network_game_server_map_pending, 0, sizeof(network_game_server_map_pending));
	network_game_server_held_player_count = 0;
	settings_sent = 0;
	memset(sent_players, NONE, sizeof(sent_players));
	for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
		server.client_machines[index].machine_index = NONE;
	for (index = 0; index < MAXIMUM_NETWORK_PLAYER_COUNT; index++)
		memset(&server.game.players[index], NONE, sizeof(server.game.players[index]));
	server.game.variant.universal_variant.teams = TRUE;
	server.game.variant_options.auto_team_balance = balance;
	server.client_machines[0].connection = &connection;
	server.client_machines[0].machine_index = 0;
	for (index = 0; teams[index]; index++)
	{
		long machine_index = index + 1;
		struct network_player player = { (signed char)machine_index, 0, (signed char)index,
			(signed char)(teams[index] == 'b' ? 1 : 0) };

		server.client_machines[machine_index].connection = &connection;
		server.client_machines[machine_index].machine_index = (short)machine_index;
		server.game.players[index] = player;
		server.game.player_count++;
	}
}

/* the players of these lobby slots are still downloading the map */
static void downloading(char const *slots)
{
	long index;

	for (index = 0; slots[index]; index++)
		needs_map[slots[index] - '0' + 1] = TRUE;
}

/* the players on each team in the settings sent */
static void sent_teams(int count[2])
{
	long index;

	count[0] = count[1] = 0;
	for (index = 0; index < MAXIMUM_NETWORK_PLAYER_COUNT; index++)
	{
		if (network_player_is_valid(&sent_players[index]) && VALID_INDEX(sent_players[index].team_index, 2))
			count[sent_players[index].team_index]++;
	}
}

int main(int argc, char **argv)
{
	char const *name = argc > 1 ? argv[1] : "";
	int count[2];

	if (!strcmp(name, "held-team-evened"))
	{
		/* ten players, five a team; four of blue's still download: the six
		who start go out three a team, not five and one */
		lobby("rrrrrbbbbb", TRUE);
		downloading("5678");
		CHECK(network_game_server_start_network_game(&server), "the game did not start");
		CHECK(settings_sent == 1 && network_game_server_held_player_count == 4,
			"fixture: %d settings sent, %ld held", settings_sent, network_game_server_held_player_count);
		sent_teams(count);
		CHECK(count[0] == 3 && count[1] == 3, "the players who started were %d red and %d blue", count[0], count[1]);
		CHECK(network_game_server_start_players[0].team_index == sent_players[0].team_index,
			"the start's own record of the players is not the settings sent");
	}
	else if (!strcmp(name, "held-odd-within-one"))
	{
		/* seven start of ten: within a player of each other */
		lobby("rrrrrbbbbb", TRUE);
		downloading("789");
		CHECK(network_game_server_start_network_game(&server), "the game did not start");
		sent_teams(count);
		CHECK(count[0] + count[1] == 7 && ABS(count[0] - count[1]) <= 1,
			"the players who started were %d red and %d blue", count[0], count[1]);
	}
	else if (!strcmp(name, "held-balance-off"))
	{
		/* with the gametype's balance off, nobody is moved */
		lobby("rrrrrbbbbb", FALSE);
		downloading("5678");
		CHECK(network_game_server_start_network_game(&server), "the game did not start");
		sent_teams(count);
		CHECK(count[0] == 5 && count[1] == 1, "the balance was off, yet the teams went out %d red and %d blue",
			count[0], count[1]);
	}
	else if (!strcmp(name, "nobody-held"))
	{
		/* nobody held: the teams go out as the lobby had them, even uneven
		ones the lobby kept (its balance off) */
		lobby("rrrb", TRUE);
		server.game.variant_options.auto_team_balance = FALSE;
		CHECK(network_game_server_start_network_game(&server), "the game did not start");
		sent_teams(count);
		CHECK(count[0] == 3 && count[1] == 1, "the teams went out %d red and %d blue", count[0], count[1]);
		lobby("rrbb", TRUE);
		CHECK(network_game_server_start_network_game(&server), "the game did not start");
		CHECK(!memcmp(sent_players, server.game.players, sizeof(sent_players)) &&
			sent_players[0].team_index == 0 && sent_players[3].team_index == 1,
			"a player changed team with nobody held");
	}
	else if (!strcmp(name, "no-teams"))
	{
		/* a game without teams: nobody's team is touched */
		lobby("rrrrrbbbbb", TRUE);
		server.game.variant.universal_variant.teams = FALSE;
		downloading("5678");
		CHECK(network_game_server_start_network_game(&server), "the game did not start");
		sent_teams(count);
		CHECK(count[0] == 5 && count[1] == 1, "a game without teams had its players moved (%d and %d)",
			count[0], count[1]);
	}
	else
	{
		fprintf(stderr, "no case %s\n", name);
		return 2;
	}
	return 0;
}
