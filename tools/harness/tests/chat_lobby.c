/*
CHAT_LOBBY.C (test)

The text chat in a network game's lobby, real code over a fake world:
port/linux/game/network_chat.c takes its lobby's kinds of message
(_distributed_message_lobby_chat_up, _down and _config) only in the lobby,
of one entry of their size each, a line up from a client's machine to the
host and the rest down from the host; the host takes a line only over that
machine's stream, from a player of the network game's list on that machine,
and sends it on to the machines that hear it (the sender's own, and in a
game with teams a team's line only to those with a player of that team); a
client takes the host's lines and settings only over the host's stream; and
a dedicated server answers "!switch" in the lobby with a notice, and the
host answers "!help" to the machine that said it.
test_chat_lobby.py takes the code (under_test.inc).
*/

#include "harness.h"

typedef unsigned short word;
#ifndef NUMBEROF
#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))
#endif
#define csmemcpy memcpy
#define csmemset memset

/* the constants, enums and structures sent (network_chat.c's,
network_distributed.h's) */
#include "config.inc"

/* the fake world: the network game's list of players, this machine's
connection, whether it is in the lobby, and whether it is a dedicated server */
struct network_player
{
	unsigned short name[12];
	char machine_index;
	char controller_index;
	char team_index;
	boolean valid;
};

struct network_game
{
	struct { struct { boolean teams; } universal_variant; } variant;
	struct network_player players[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
};

struct chat_mute { boolean active; };

static struct network_game game;
static short connection = _game_connection_network_server;
static boolean lobby = TRUE;
static boolean server_mode;
static boolean chat_off_noticed;
static struct chat_rate { int unused; } chat_rates[MAXIMUM_CHAT_MACHINES];
static struct chat_mute chat_mutes[4];

/* what the code did: the line the host sent on (its sender and channel),
the line or notice a client showed, and the host's last notice to a machine */
static short sent_player = NONE;
static short sent_channel = NONE;
static short shown_player = NONE;
static boolean shown_notice;
static long noticed_machine = NONE;

static short game_connection(void) { return connection; }
static short network_game_client_get_local_machine_index(void) { return server_mode ? NONE : 2; }
static boolean chat_host(void) { return connection == _game_connection_network_server; }
static boolean chat_in_lobby(void) { return lobby; }
static struct network_game *chat_lobby_game(void) { return &game; }
static boolean network_player_is_valid(struct network_player const *player) { return player->valid; }
static int halo_server_mode(void) { return server_mode; }
static unsigned long system_milliseconds(void) { return 0; }
static boolean chat_rate_take(struct chat_rate *rate, unsigned long now) { (void)rate; (void)now; return TRUE; }
static short chat_text_clean(char *destination, char const *source, short size)
{
	strncpy(destination, source, (size_t)size - 1);
	destination[size - 1] = 0;
	return (short)strlen(destination);
}
static void chat_lobby_name_ascii(struct network_player const *player, char *name)
{
	short index;

	for (index = 0; index < 11 && player->name[index]; index++)
		name[index] = (char)player->name[index];
	name[index] = 0;
}
static boolean server_commands_op_login(long machine, long controller, char const *name, char const *text)
{
	(void)machine; (void)controller; (void)name; (void)text;
	return FALSE;
}
static boolean server_commands_op_chat(long machine, long controller, char const *name, char const *text)
{
	(void)machine; (void)controller; (void)name; (void)text;
	return FALSE;
}
static boolean server_commands_player_is_op(long machine, long controller) { (void)machine; (void)controller; return FALSE; }
static boolean chat_name_claims_op(char const *name) { (void)name; return FALSE; }
static boolean chat_text_claims_op(char const *text) { (void)text; return FALSE; }
static boolean chat_team_switch_command(char const *text) { return !strcmp(text, "!switch"); }
static char const *chat_command_word(char const *text, char const *word) { return !strcmp(text, word) ? "" : NULL; }
static void chat_host_notice(long machine_index, char const *text) { (void)text; noticed_machine = machine_index; }
static void chat_host_help(long machine_index, boolean op) { (void)op; noticed_machine = machine_index; }
static struct chat_mute *chat_mute_find(struct chat_mute *mutes, long count, char const *name, unsigned long now)
{
	(void)mutes; (void)count; (void)name; (void)now;
	return NULL;
}
static short chat_mute_minutes_left(struct chat_mute *mute, unsigned long now) { (void)mute; (void)now; return 1; }
static char const *chat_minutes_plural(short minutes) { return minutes == 1 ? "" : "s"; }
static byte chat_host_config_flags(void) { return (byte)FLAG(_chat_config_allowed_bit); }
static char const *chat_refused(short flags, char const *text) { (void)text; return flags ? NULL : "off"; }
static short chat_filter_mode_now(void) { return _chat_filter_off; }
static long chat_filter_marks(char const *text, unsigned char *marked) { (void)text; (void)marked; return 0; }
static void chat_filter_star(char *text, unsigned char const *marked, long length) { (void)text; (void)marked; (void)length; }
#define platform_log(...) ((void)0)
static void chat_lobby_host_send(short player_index, short channel, char const *text)
{
	(void)text;
	sent_player = player_index;
	sent_channel = channel;
}
static void chat_add_notice(char const *text) { (void)text; shown_notice = TRUE; }
static void chat_lobby_add_line(short player_index, short channel, char const *text, boolean host_name)
{
	(void)channel; (void)text; (void)host_name;
	shown_player = player_index;
}

/* Observe the server's decision before the distributed handlers run. */
struct network_game_server { word state; };
struct network_game_server_client_machine { boolean joined, loaded; long index; };
static long forwarded;
#define network_game_server_client_machine_is_joined_to_game(s, m) ((m)->joined)
#define network_game_server_client_machine_is_loaded(s, m) ((m)->loaded)
#define network_game_server_get_state(s, substate) ((s)->state)
#define network_game_server_get_client_machine(s, m, i) ((*(i) = (m)->index) != NONE)
#define network_distributed_handle_stream_message(i, data, size) (forwarded = (i))

#include "under_test.inc"

/* a player of the list, by place, on a machine and a team */
static void player(short place, char machine, char team)
{
	game.players[place].valid = TRUE;
	game.players[place].machine_index = machine;
	game.players[place].team_index = team;
	game.players[place].name[0] = (unsigned short)('A' + place);
}

/* a message of the lobby's kind: one line, or (config) the host's settings;
its size as sent, or another */
static struct
{
	struct distributed_message_header header;
	struct distributed_chat_line line;
} message;

static word line_message(byte type, short player_index, byte flags, char const *text)
{
	memset(&message, 0, sizeof(message));
	message.header.type = type;
	message.header.count = 1;
	message.line.player_index = (byte)player_index;
	message.line.flags = flags;
	strcpy(message.line.text, text);
	return (word)sizeof(message);
}

static void handle(long machine_index, word size, boolean from_stream)
{
	sent_player = NONE;
	sent_channel = NONE;
	shown_player = NONE;
	shown_notice = FALSE;
	noticed_machine = NONE;
	CHECK(network_chat_handles_lobby_message((word const *)&message, size), "a lobby message not taken");
	network_chat_handle_lobby_message(machine_index, (word const *)&message, size, from_stream);
}

static long stream(word state, boolean joined, boolean loaded, byte type, byte count, short size_change)
{
	struct network_game_server server = {state};
	struct network_game_server_client_machine machine = {joined, loaded, 1};
	word size = line_message(type, 1, 0, "gg");

	message.header.count = count;
	forwarded = NONE;
	network_game_server_handle_distributed_stream(&server, &machine, (word const *)&message, size + size_change);
	return forwarded;
}

int main(int argc, char **argv)
{
	const char *name = argc > 1 ? argv[1] : "";

	/* the host's machine 0, a client's 1 with places 1 and 2, another's 2
	with place 3 */
	player(0, 0, 0);
	player(1, 1, 0);
	player(2, 1, 1);
	player(3, 2, 1);
	if (!strcmp(name, "stream"))
	{
		word pre = _network_game_server_state_pregame;
		word post = _network_game_server_state_postgame;
		word playing = _network_game_server_state_ingame;
		byte lobby_line = _distributed_message_lobby_chat_up;
		byte line = _distributed_message_chat_up;

		CHECK(stream(pre, TRUE, FALSE, lobby_line, 1, 0) == 1, "lost a remote lobby line");
		CHECK(stream(pre, TRUE, FALSE, _distributed_message_lobby_reply, 1, 0) == 1, "lost a lobby reply");
		CHECK(stream(pre, FALSE, FALSE, _distributed_message_lobby_reply, 1, 0) == NONE, "unjoined lobby reply");
		CHECK(stream(playing, TRUE, TRUE, _distributed_message_lobby_reply, 1, 0) == NONE, "lobby reply reached a round");
		CHECK(stream(post, TRUE, TRUE, _distributed_message_lobby_reply, 1, 0) == NONE, "lobby reply reached the report");
		CHECK(stream(post, TRUE, TRUE, line, 1, 0) == 1, "lost a remote carnage report line");
		CHECK(stream(pre, FALSE, FALSE, lobby_line, 1, 0) == NONE, "unjoined machine spoke");
		CHECK(stream(post, TRUE, FALSE, line, 1, 0) == NONE, "unloaded machine spoke");
		CHECK(stream(pre, TRUE, TRUE, line, 1, 0) == NONE, "round line reached the lobby");
		CHECK(stream(post, TRUE, TRUE, lobby_line, 1, 0) == NONE, "lobby line reached the report");
		CHECK(stream(pre, TRUE, FALSE, _distributed_message_lobby_chat_down, 1, 0) == NONE, "wrong direction");
		CHECK(stream(pre, TRUE, FALSE, lobby_line, 1, -1) == NONE, "short line");
		CHECK(stream(post, TRUE, TRUE, line, 2, 0) == NONE, "wrong count");
		CHECK(stream(post, TRUE, TRUE, _distributed_message_batch, 1, 0) == NONE, "postgame batch");
		CHECK(stream(playing, TRUE, TRUE, _distributed_message_batch, 1, 0) == 1, "lost an in-game batch");
		CHECK(stream(playing, TRUE, FALSE, line, 1, 0) == NONE, "unloaded in-game machine spoke");
	}
	else if (!strcmp(name, "hears"))
	{
		/* without teams: everyone hears everyone's and a team's line, a
		vehicle's only the sender's machine (no one rides one in the lobby) */
		CHECK(chat_lobby_machine_hears(&game, 2, 1, _chat_channel_everyone), "a line not heard by another machine");
		CHECK(chat_lobby_machine_hears(&game, 2, 1, _chat_channel_team), "a team's line kept from a game without teams");
		CHECK(!chat_lobby_machine_hears(&game, 2, 1, _chat_channel_vehicle), "a vehicle's line heard in the lobby");
		CHECK(chat_lobby_machine_hears(&game, 1, 1, _chat_channel_vehicle), "a vehicle's line not back to the sender");
	}
	else if (!strcmp(name, "hears-team"))
	{
		/* with teams: a team's line only to machines with a player of it, and
		the sender's */
		game.variant.universal_variant.teams = TRUE;
		CHECK(!chat_lobby_machine_hears(&game, 2, 1, _chat_channel_team), "the red team's line heard by blue alone");
		CHECK(chat_lobby_machine_hears(&game, 0, 1, _chat_channel_team), "the red team's line not heard by red");
		CHECK(chat_lobby_machine_hears(&game, 2, 2, _chat_channel_team), "blue's line not heard by blue");
		CHECK(chat_lobby_machine_hears(&game, 1, 3, _chat_channel_team), "blue's line kept from a machine with blue");
		CHECK(chat_lobby_machine_hears(&game, 2, 1, _chat_channel_everyone), "a line to everyone kept from blue");
	}
	else if (!strcmp(name, "up"))
	{
		/* the host takes a client's line from that machine's own player, over
		its stream, in the lobby */
		word size = line_message(_distributed_message_lobby_chat_up, 2, (byte)FLAG(_chat_line_team_bit), "hi");

		handle(1, size, TRUE);
		CHECK(sent_player == 2 && sent_channel == _chat_channel_team, "a client's line not sent on: %d %d",
			sent_player, sent_channel);
		handle(2, size, TRUE);
		CHECK(sent_player == NONE, "another machine's player's line sent on");
		handle(1, size, FALSE);
		CHECK(sent_player == NONE, "a line off the machine's stream sent on");
		handle(1, (word)(size - 1), TRUE);
		CHECK(sent_player == NONE, "a line of the wrong size sent on");
		line_message(_distributed_message_lobby_chat_up, 200, 0, "hi");
		handle(1, size, TRUE);
		CHECK(sent_player == NONE, "a line of a place past the list sent on");
		line_message(_distributed_message_lobby_chat_up, 2, 0, "hi");
		message.header.count = 2;
		handle(1, size, TRUE);
		CHECK(sent_player == NONE, "a message of two lines' count taken");
		line_message(_distributed_message_lobby_chat_up, 2, 0, "hi");
		lobby = FALSE;
		handle(1, size, TRUE);
		CHECK(sent_player == NONE, "a lobby's line taken in a round");
		lobby = TRUE;
		connection = _game_connection_network_client;
		handle(NONE, size, TRUE);
		CHECK(sent_player == NONE, "a client took a line up");
	}
	else if (!strcmp(name, "switch"))
	{
		/* a dedicated server answers "!switch" with a notice, sending it on to
		no one */
		word size = line_message(_distributed_message_lobby_chat_up, 1, 0, "!switch");

		server_mode = TRUE;
		handle(1, size, TRUE);
		CHECK(sent_player == NONE && noticed_machine == 1, "\"!switch\" in the lobby sent on, or not answered");
	}
	else if (!strcmp(name, "help"))
	{
		/* "!help" is answered to the machine that said it, sent on to no one */
		word size = line_message(_distributed_message_lobby_chat_up, 1, 0, "!help");

		handle(1, size, TRUE);
		CHECK(sent_player == NONE && noticed_machine == 1, "\"!help\" in the lobby sent on, or not answered");
	}
	else if (!strcmp(name, "down"))
	{
		/* a client shows the host's line and notice over its stream alone */
		word size = line_message(_distributed_message_lobby_chat_down, 3, 0, "hi");

		connection = _game_connection_network_client;
		handle(NONE, size, TRUE);
		CHECK(shown_player == 3, "the host's line not shown");
		handle(NONE, size, FALSE);
		CHECK(shown_player == NONE, "a line off the host's stream shown");
		handle(1, size, TRUE);
		CHECK(shown_player == NONE, "a line down from a client's machine shown");
		line_message(_distributed_message_lobby_chat_down, 3, (byte)FLAG(_chat_line_notice_bit), "muted");
		handle(NONE, size, TRUE);
		CHECK(shown_notice && shown_player == NONE, "the host's notice not shown as one");
		connection = _game_connection_network_server;
		line_message(_distributed_message_lobby_chat_down, 3, 0, "hi");
		handle(NONE, size, TRUE);
		CHECK(shown_player == NONE, "the host showed a line down");
	}
	else if (!strcmp(name, "config"))
	{
		/* a client takes the host's settings in the lobby over its stream,
		of their size */
		struct
		{
			struct distributed_message_header header;
			struct distributed_chat_config config;
		} settings;
		word size = (word)sizeof(settings);

		memset(&settings, 0, sizeof(settings));
		settings.header.type = _distributed_message_lobby_chat_config;
		settings.header.count = 1;
		settings.config.flags = (byte)(FLAG(_chat_config_allowed_bit) | FLAG(_chat_config_host_machine_bit));
		settings.config.pad[0] = 4;
		memcpy(&message, &settings, sizeof(settings));
		connection = _game_connection_network_client;
		handle(NONE, (word)(size + 1), TRUE);
		CHECK(!chat_config.lobby_known, "settings of the wrong size taken");
		handle(NONE, size, FALSE);
		CHECK(!chat_config.lobby_known, "settings off the host's stream taken");
		/* (the chat's "off" notice shown again with the first settings) */
		chat_off_noticed = TRUE;
		handle(NONE, size, TRUE);
		CHECK(!chat_off_noticed, "the off notice kept over the host's first settings");
		CHECK(chat_config.lobby_known && chat_config.flags == FLAG(_chat_config_allowed_bit) &&
			chat_config.host_named && chat_config.host_machine == 4, "the host's settings not taken: %d %d %d",
			chat_config.lobby_known, chat_config.flags, chat_config.host_machine);
		CHECK(network_chat_lobby_host_machine() == 4, "the roster lost the host");
		settings.config.pad[0] = 255;
		memcpy(&message, &settings, size);
		handle(NONE, size, TRUE);
		CHECK(network_chat_lobby_host_machine() == NONE, "an invalid machine marked as host");
		settings.config.flags = 0;
		memcpy(&message, &settings, size);
		handle(NONE, size, TRUE);
		CHECK(network_chat_lobby_host_machine() == NONE, "the dedicated server's first visitor marked as host");
		connection = _game_connection_network_server;
		CHECK(network_chat_lobby_host_machine() == 2, "host lost its own machine");
		server_mode = TRUE;
		CHECK(network_chat_lobby_host_machine() == NONE, "the dedicated server has no player");
	}
	else
	{
		fprintf(stderr, "unknown case %s\n", name);
		return 2;
	}
	return 0;
}
