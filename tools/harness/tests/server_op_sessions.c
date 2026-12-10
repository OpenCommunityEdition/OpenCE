/* Exercise dedicated-server OP sessions with two controllers on one connection. */
#include "harness.h"
#include <ctype.h>
#include "config.inc"

enum { MAXIMUM_LOCAL_PLAYERS = 4, MAXIMUM_OP_MACHINES = 2, MAXIMUM_SLOTS = 4,
	MAXIMUM_OPS = 4, MAXIMUM_OP_LINES_PENDING = 8, SERVER_COMMAND_LINE_SIZE = 256, OP_REFUSED_SECONDS = 5 };
#define VALID_INDEX(index, limit) ((index) >= 0 && (index) < (limit))
#define csmemset memset
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#include "sessions.inc"

struct network_player { long machine_index, controller_index; };
struct network_game { struct network_player players[MAXIMUM_SLOTS]; };
static struct network_game roster;
static unsigned long address = 1, now;
static long commands;
static struct network_game *server_game(void) { return &roster; }
static int halo_server_mode(void) { return TRUE; }
static void server_ops_load(void) {}
static unsigned long network_game_server_machine_address(long machine) { return machine == 1 ? address : 0; }
static unsigned long system_milliseconds(void) { return now; }
#define server_log(...) ((void)0)
#define distributed_send_notice_to_machine(machine, text) ((void)0)
#define send_notice(machine, text) ((void)0)
#define server_console_free free

static char *server_commands_run(const char *line, int role, int origin, boolean *succeeded)
{
	CHECK(!strcmp(line, "sv_map_next"), "unexpected command: %s", line);
	commands++;
	*succeeded = TRUE;
	return NULL;
}
enum { _server_role_moderator, _server_origin_web };
static void p2p_sha256(const void *data, int size, unsigned char *digest)
{
	memset(digest, 0, 32);
	memcpy(digest, data, size);
}
#include "under_test.inc"

int main(void)
{
	struct network_player first = {1, 0}, second = {1, 1};
	memset(&roster, -1, sizeof(roster));
	roster.players[0] = first;
	roster.players[1] = second;
	server_ops.count = 2;
	op_code_hash("aaaaaaaaaa", server_ops.list[0].code_hash);
	op_code_hash("bbbbbbbbbb", server_ops.list[1].code_hash);
	server_commands_op_login(1, 1, "Second", "!op wrong");
	server_commands_op_login(1, 0, "First", "!op aaaaaaaaaa");
	CHECK(!server_commands_machine_is_op(1), "failed login at time zero did not start the machine cooldown");
	now += OP_REFUSED_SECONDS * 1000;
	server_commands_op_login(1, 0, "First", "!op aaaaaaaaaa");
	CHECK(!server_commands_player_is_op(1, 1), "the other controller inherited the first login");
	server_commands_op_login(1, 1, "Second", "!op bbbbbbbbbb");
	CHECK(server_ops_player_op(1, 0) == 0 && server_ops_player_op(1, 1) == 1, "second login displaced the first");

	/* The next map assigns different player slots to the same network players. */
	memset(&roster, -1, sizeof(roster));
	roster.players[2] = second;
	roster.players[3] = first;
	server_commands_op_chat(roster.players[2].machine_index, roster.players[2].controller_index, "Second", "!next");
	server_commands_op_chat(roster.players[3].machine_index, roster.players[3].controller_index, "First", "!next");
	server_commands_op_update();
	CHECK(commands == 2, "a controller lost its commands across rounds");

	server_commands_op_chat(1, 0, "First", "!next");
	server_commands_op_chat(1, 1, "Second", "!next");
	roster.players[3].machine_index = NONE;
	server_commands_player_left(1, 0);
	server_commands_op_login(1, 0, "First", "!op aaaaaaaaaa");
	CHECK(!server_commands_player_is_op(1, 0), "a departed controller signed back in before its datum quit");
	CHECK(server_commands_machine_is_op(1), "departing controller removed the other OP's vote protection");
	roster.players[3] = first;
	server_commands_op_login(1, 0, "Returning", "!op aaaaaaaaaa");
	server_commands_op_update();
	CHECK(commands == 3, "ran a departed player's queued command or discarded the other player's command");

	op_code_hash("cccccccccc", server_ops.list[1].code_hash);
	CHECK(!server_commands_player_is_op(1, 1) && server_commands_player_is_op(1, 0), "rotation affected the wrong OP");
	address++;
	CHECK(!server_commands_machine_is_op(1), "another address inherited a grant");
	address--;
	server_commands_op_chat(1, 0, "Returning", "!next");
	server_commands_clear_machine(1);
	CHECK(!server_commands_machine_is_op(1), "replacement connection inherited grants at the same address");
	server_commands_op_login(1, 0, "Returning", "!op aaaaaaaaaa");
	server_commands_op_update();
	CHECK(commands == 3, "replacement connection inherited a queued command");
	return 0;
}
