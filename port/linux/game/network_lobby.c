/*
NETWORK_LOBBY.C

The lobby has no simulation ticks to acknowledge. The host sends a status
once a second on each participating machine's stream and measures how
long its reply takes. The roster uses machine slots, shared by all the
players on one machine. Older clients receive neither message.
*/

#include "cseries.h"
#include "game/game.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"
#include "network_distributed.h"
#include "network_lobby.h"
#include "custom_edition_cache.h"
#include "mcc_cache.h"
#include "../src/p2p.h"

#include <string.h>

boolean network_distributed_client_send_reliably(void *message, word size);
boolean network_distributed_server_send_to_machine_reliably(long machine_index, void *message, word size);
short network_distributed_server_machines(long *machine_indices, short maximum);
unsigned long system_milliseconds(void);
long config_integer(char const *name);
char const *config_string(char const *name);

int network_lobby_map_format(char const *level)
{
	if (!level || !*level)
		return P2P_MAP_UNKNOWN;
	if (mcc_level_name(level))
		return P2P_MAP_MCC;
	return custom_edition_level_name(level) ? P2P_MAP_CE : P2P_MAP_XBOX;
}

/* System link reports occupied slots, without a separate count of bots. */
boolean network_lobby_listing(short index, struct p2p_local_game *local, struct p2p_listing *listing)
{
	struct network_advertised_game_summary game;

	if (!network_game_client_port_advertised_game_summary(index, &game) ||
		game.maximum_player_count < 1 || game.maximum_player_count > HALO_PORT_MAXIMUM_NETWORK_PLAYERS ||
		game.player_count < 0 || game.player_count > HALO_PORT_MAXIMUM_NETWORK_PLAYERS)
	{
		return FALSE;
	}
	local->index = index;
	csmemcpy(local->name, game.name, sizeof(local->name));
	csmemcpy(local->level, game.map_name, sizeof(local->level));
	csmemset(listing, 0, sizeof(*listing));
	listing->local = local;
	listing->network_version = game.version;
	listing->engine_type = (byte)game.engine_type;
	listing->kind = game.kind;
	listing->has_teams = game.has_teams;
	listing->dedicated = game.dedicated;
	listing->open = game.open;
	listing->in_progress = game.in_progress;
	listing->player_count = (byte)game.player_count;
	listing->maximum_player_count = (byte)game.maximum_player_count;
	listing->bot_count = -1;
	listing->map_format = (byte)network_lobby_map_format(game.map_name);
	return TRUE;
}

enum
{
	LOBBY_UPDATE_MILLISECONDS = 1000,
	LOBBY_TIMEOUT_MILLISECONDS = 3000,
};

struct distributed_lobby_status_message
{
	struct distributed_message_header header;
	unsigned long sent_at;
	short ping[HALO_PORT_MAXIMUM_NETWORK_MACHINES];
	byte percent;
	byte multiplier;
	byte pad[2];
};

struct distributed_lobby_reply_message
{
	struct distributed_message_header header;
	unsigned long sent_at;
};

static struct
{
	boolean active;
	unsigned long updated;
	boolean pending[HALO_PORT_MAXIMUM_NETWORK_MACHINES];
	struct distributed_lobby_status_message status;
} lobby;

void network_lobby_reset(void)
{
	csmemset(&lobby, 0, sizeof(lobby));
}

static boolean lobby_current(void)
{
	return lobby.active && system_milliseconds() - lobby.updated < LOBBY_TIMEOUT_MILLISECONDS;
}

long network_lobby_ping(short machine_index)
{
	if (machine_index < 0 || machine_index >= HALO_PORT_MAXIMUM_NETWORK_MACHINES)
		return NONE;
	if (global_network_game_server_get() && machine_index == network_game_client_get_local_machine_index())
		return 0;
	return lobby_current() ? lobby.status.ping[machine_index] : NONE;
}

boolean network_lobby_enemies(short *percent, short *multiplier)
{
	*percent = 0;
	*multiplier = 0;
	if (global_network_game_server_get())
	{
		char const *mode = config_string("network.coop_enemies_mode");

		if (!strcmp(mode, "per_player"))
			*percent = (short)PIN(config_integer("network.coop_enemies"), 25, 200);
		else if (!strcmp(mode, "multiplier"))
			*multiplier = (short)PIN(config_integer("network.coop_enemies_multiplier"), 2, 32);
		return TRUE;
	}
	if (!lobby_current())
		return FALSE;
	*percent = lobby.status.percent;
	*multiplier = lobby.status.multiplier;
	return TRUE;
}

static void lobby_header(struct distributed_message_header *header, byte type, word size)
{
	csmemset(header, 0, sizeof(*header));
	build_message_header(&header->header, size, 2, 0);
	header->type = type;
	header->count = 1;
}

void network_lobby_host_update(boolean cooperative)
{
	unsigned long now = system_milliseconds();
	struct distributed_lobby_status_message status;
	long machines[HALO_PORT_MAXIMUM_NETWORK_MACHINES];
	short count, index, host, percent, multiplier;

	if (lobby.active && now - lobby.updated < LOBBY_UPDATE_MILLISECONDS)
		return;
	host = network_game_client_get_local_machine_index();
	count = network_distributed_server_machines(machines, HALO_PORT_MAXIMUM_NETWORK_MACHINES);
	csmemset(&status, 0, sizeof(status));
	csmemset(status.ping, 0xFF, sizeof(status.ping));
	lobby_header(&status.header, _distributed_message_lobby_status, sizeof(status));
	status.sent_at = now;
	if (cooperative)
	{
		network_lobby_enemies(&percent, &multiplier);
		status.percent = (byte)percent;
		status.multiplier = (byte)multiplier;
	}
	for (index = 0; index < count; index++)
	{
		long machine = machines[index];

		if (machine >= 0 && machine < HALO_PORT_MAXIMUM_NETWORK_MACHINES && !lobby.pending[machine] &&
			network_game_server_supports(machine, HALO_PORT_JOIN_LOBBY))
			status.ping[machine] = (short)network_lobby_ping((short)machine);
	}
	if (host >= 0 && host < HALO_PORT_MAXIMUM_NETWORK_MACHINES)
		status.ping[host] = 0;
	lobby.active = TRUE;
	lobby.updated = now;
	lobby.status = status;
	csmemset(lobby.pending, 0, sizeof(lobby.pending));
	for (index = 0; index < count; index++)
	{
		long machine = machines[index];

		if (machine >= 0 && machine < HALO_PORT_MAXIMUM_NETWORK_MACHINES && machine != host &&
			network_game_server_supports(machine, HALO_PORT_JOIN_LOBBY))
		{
			lobby.pending[machine] = network_distributed_server_send_to_machine_reliably(machine, &status, sizeof(status));
		}
	}
}

boolean network_lobby_handles_message(word const *message, word size)
{
	struct distributed_message_header header;

	if (size < sizeof(header))
		return FALSE;
	csmemcpy(&header, message, sizeof(header));
	return header.type == _distributed_message_lobby_status || header.type == _distributed_message_lobby_reply;
}

/* called only for an unbatched message from the sender's stream */
void network_lobby_handle_message(long machine_index, word const *message, word size)
{
	unsigned long now = system_milliseconds();
	struct distributed_lobby_reply_message reply;

	if (machine_index != NONE)
	{
		unsigned long elapsed = now - lobby.updated;

		if (!global_network_game_server_get() || machine_index < 0 || machine_index >= HALO_PORT_MAXIMUM_NETWORK_MACHINES ||
			!lobby.pending[machine_index] || !network_game_server_supports(machine_index, HALO_PORT_JOIN_LOBBY) ||
			size != sizeof(reply) || elapsed >= LOBBY_UPDATE_MILLISECONDS)
			return;
		csmemcpy(&reply, message, sizeof(reply));
		if (reply.header.type != _distributed_message_lobby_reply || reply.header.count != 1 || reply.sent_at != lobby.updated)
			return;
		lobby.pending[machine_index] = FALSE;
		lobby.status.ping[machine_index] = (short)elapsed;
	}
	else
	{
		struct distributed_lobby_status_message status;
		short index;

		if (global_network_game_server_get() || !network_game_client_lobby_status_enabled() ||
			size != sizeof(status) || (lobby.active && now - lobby.updated < LOBBY_UPDATE_MILLISECONDS / 2))
			return;
		csmemcpy(&status, message, sizeof(status));
		if (status.header.type != _distributed_message_lobby_status || status.header.count != 1 ||
			(status.percent && (status.multiplier || status.percent < 25 || status.percent > 200)) ||
			status.multiplier == 1 || status.multiplier > 32)
			return;
		for (index = 0; index < HALO_PORT_MAXIMUM_NETWORK_MACHINES; index++)
		{
			if (status.ping[index] < NONE || status.ping[index] >= LOBBY_UPDATE_MILLISECONDS)
				return;
		}
		lobby.active = TRUE;
		lobby.updated = now;
		lobby.status = status;
		lobby_header(&reply.header, _distributed_message_lobby_reply, sizeof(reply));
		reply.sent_at = status.sent_at;
		network_distributed_client_send_reliably(&reply, sizeof(reply));
	}
}
