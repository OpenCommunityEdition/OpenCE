/*
NETWORK_HOST_POLICY.C

Host-replicated policies sent reliably to every client on ready and on change:
- mouse aim-assist block (_distributed_message_aim_assist_policy, 90): until
  the host's policy arrives, a client cannot opt in to mouse magnetism;
- shield effects (_distributed_message_shield_effects, 91): stock, glow,
  light_show, overshield combinations, or "players" (each player's own); online
  co-op always uses each player's own;
- permission to use a local shield look (_distributed_message_shield_look,
  113), independent of glow and overshield;
- permission to show the kill feed (_distributed_message_kill_feed, 114): a
  client whose host has not said, an older build's, goes by its own setting;
- vehicle riding map choice & latched values (_distributed_message_vehicle_riding_map,
  107): the map's riding override and the host's latched riding tuning.
*/
#include "cseries.h"
#include "game/game.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "networking/network_game_globals.h"
#include "network_coop.h"
#include "network_distributed.h"
#include "network_host_policy.h"
#include "vehicle_riding.h"
#include <string.h>

int config_boolean(char const *name);
char const *config_string(char const *name);
unsigned long config_changes(void);

static char const *const shield_effects_names[NUMBER_OF_SHIELD_EFFECTS] =
{
	"stock", "glow", "light_show", "overshield", "glow_overshield", "light_show_overshield", "players"
};

static boolean client_blocks_mouse = TRUE;
static short sent_aim_assist = NONE;

static short client_shield_effects = _shield_effects_stock;
static short sent_shield_effects = NONE;

static boolean client_allows_shield_look;
static short sent_shield_look = NONE;

static boolean client_allows_kill_feed = TRUE;
static short sent_kill_feed = NONE;

static short sent_riding_map = NONE;
static boolean sent_riding;
static struct distributed_riding_latched sent_riding_values;

struct host_policy_word_message
{
	struct distributed_message_header header;
	word value;
	word reserved;
};

struct distributed_riding_map_message
{
	struct distributed_message_header header;
	word map;
	word reserved;
	struct distributed_riding_latched values;
};

static short host_block_mouse(void)
{
	return config_boolean("network.block_mouse_aim_assist") != 0;
}

/* the host's shield-effects choice, read again when a setting changes (asked
for each unit drawn) */
static short host_shield_effects(void)
{
	static unsigned long read_at = (unsigned long)-1;
	static short effects = _shield_effects_stock;

	if (read_at != config_changes())
	{
		char const *name = config_string("network.shield_effects");
		short index;

		read_at = config_changes();
		effects = _shield_effects_stock;
		for (index = 0; name && index < NUMBER_OF_SHIELD_EFFECTS; index++)
		{
			if (!strcmp(name, shield_effects_names[index]))
				effects = index;
		}
	}
	return effects;
}

static void riding_map_fill(struct distributed_riding_map_message *message)
{
	memset(message, 0, sizeof(*message));
	message->map = (word)(vehicle_riding_map() + 1);
	vehicle_riding_latched_get(&message->values);
}

static void host_policy_send_word(long machine_index, byte type, word value)
{
	struct host_policy_word_message message;

	memset(&message, 0, sizeof(message));
	message.value = value;
	if (machine_index != NONE)
		distributed_send_to_machine_reliably(machine_index, &message, type, 1, sizeof(message));
	else
		distributed_send(&message, type, 1, sizeof(message), _distributed_to_clients_reliably);
}

static void host_policy_update_word(short *sent, byte type, short value)
{
	if (*sent == value)
		return;
	*sent = value;
	host_policy_send_word(NONE, type, (word)value);
}

static boolean host_policy_accept(
	long machine_index,
	word const *data,
	word size,
	boolean require_playing,
	word expected_size,
	void *out)
{
	if (machine_index != NONE || game_connection() != _game_connection_network_client ||
		(require_playing && (!game_in_progress() || main_menu_is_active())) ||
		network_connection_last_read_was_unreliable() || size != expected_size)
	{
		return FALSE;
	}
	memcpy(out, data, expected_size);
	return TRUE;
}

void network_host_policy_reset(void)
{
	client_blocks_mouse = TRUE;
	sent_aim_assist = NONE;
	client_shield_effects = _shield_effects_stock;
	sent_shield_effects = NONE;
	client_allows_shield_look = FALSE;
	sent_shield_look = NONE;
	client_allows_kill_feed = TRUE;
	sent_kill_feed = NONE;
	vehicle_riding_map_received(NONE);
	vehicle_riding_latched_forget();
	sent_riding_map = NONE;
	sent_riding = FALSE;
}

boolean network_aim_assist_block_mouse(void)
{
	if (!game_in_progress() || main_menu_is_active())
		return FALSE;
	if (game_connection() == _game_connection_network_server)
		return host_block_mouse() != 0;
	return game_connection() == _game_connection_network_client && client_blocks_mouse;
}

short network_shield_effects(void)
{
	short effects = NONE;

	if (network_coop_active())
		return NONE;
	if (game_connection() == _game_connection_network_server)
		effects = host_shield_effects();
	else if (game_connection() == _game_connection_network_client)
		effects = client_shield_effects;
	return effects == _shield_effects_players ? NONE : effects;
}

boolean network_shield_look_allowed(void)
{
	if (network_coop_active())
		return TRUE;
	if (game_connection() == _game_connection_network_server)
	{
		static unsigned long read_at = (unsigned long)-1;
		static boolean allowed;
		unsigned long changes = config_changes();

		if (read_at != changes)
		{
			read_at = changes;
			allowed = config_boolean("network.allow_shield_look") != 0;
		}
		return allowed;
	}
	if (game_connection() == _game_connection_network_client)
		return client_allows_shield_look;
	return TRUE;
}

boolean network_kill_feed_allowed(void)
{
	if (game_connection() == _game_connection_network_server)
		return config_boolean("network.kill_feed") != 0;
	if (game_connection() == _game_connection_network_client)
		return client_allows_kill_feed;
	return TRUE;
}

void network_host_policy_send(long machine_index)
{
	struct distributed_riding_map_message riding;

	if (machine_index == NONE || game_connection() != _game_connection_network_server)
		return;
	host_policy_send_word(machine_index, _distributed_message_aim_assist_policy, (word)host_block_mouse());
	host_policy_send_word(machine_index, _distributed_message_shield_effects, (word)host_shield_effects());
	host_policy_send_word(machine_index, _distributed_message_shield_look, network_shield_look_allowed());
	host_policy_send_word(machine_index, _distributed_message_kill_feed, network_kill_feed_allowed());
	riding_map_fill(&riding);
	distributed_send_to_machine_reliably(machine_index, &riding,
		_distributed_message_vehicle_riding_map, 1, sizeof(riding));
}

void network_host_policy_update(void)
{
	struct distributed_riding_map_message riding;

	if (!game_in_progress() || main_menu_is_active() ||
		game_connection() != _game_connection_network_server)
	{
		return;
	}
	host_policy_update_word(&sent_aim_assist, _distributed_message_aim_assist_policy, host_block_mouse());
	host_policy_update_word(&sent_shield_effects, _distributed_message_shield_effects, host_shield_effects());
	host_policy_update_word(&sent_shield_look, _distributed_message_shield_look, network_shield_look_allowed());
	host_policy_update_word(&sent_kill_feed, _distributed_message_kill_feed, network_kill_feed_allowed());
	riding_map_fill(&riding);
	if (!sent_riding || sent_riding_map != vehicle_riding_map() ||
		memcmp(&sent_riding_values, &riding.values, sizeof(sent_riding_values)))
	{
		sent_riding = TRUE;
		sent_riding_map = vehicle_riding_map();
		sent_riding_values = riding.values;
		distributed_send(&riding, _distributed_message_vehicle_riding_map, 1, sizeof(riding),
			_distributed_to_clients_reliably);
	}
}

boolean network_host_policy_handles_message(word const *message, word size)
{
	struct distributed_message_header header;

	if (size < sizeof(header))
		return FALSE;
	memcpy(&header, message, sizeof(header));
	return header.type == _distributed_message_aim_assist_policy ||
		header.type == _distributed_message_shield_effects ||
		header.type == _distributed_message_shield_look ||
		header.type == _distributed_message_kill_feed ||
		header.type == _distributed_message_vehicle_riding_map;
}

void network_host_policy_handle_message(long machine_index, word const *data, word size)
{
	struct distributed_message_header header;

	if (size < sizeof(header))
		return;
	memcpy(&header, data, sizeof(header));
	if (GET_MESSAGE_TYPE(header.header) != 2 || header.count != 1)
		return;
	if (header.type == _distributed_message_aim_assist_policy)
	{
		struct host_policy_word_message message;

		if (host_policy_accept(machine_index, data, size, TRUE, sizeof(message), &message) &&
			message.value <= 1 && message.reserved == 0)
		{
			client_blocks_mouse = message.value != 0;
		}
	}
	else if (header.type == _distributed_message_shield_effects)
	{
		struct host_policy_word_message message;

		if (host_policy_accept(machine_index, data, size, FALSE, sizeof(message), &message) &&
			message.value < NUMBER_OF_SHIELD_EFFECTS && message.reserved == 0)
		{
			client_shield_effects = (short)message.value;
		}
	}
	else if (header.type == _distributed_message_shield_look)
	{
		struct host_policy_word_message message;

		if (host_policy_accept(machine_index, data, size, FALSE, sizeof(message), &message) &&
			message.value <= 1 && message.reserved == 0)
		{
			client_allows_shield_look = message.value != 0;
		}
	}
	else if (header.type == _distributed_message_kill_feed)
	{
		struct host_policy_word_message message;

		if (host_policy_accept(machine_index, data, size, FALSE, sizeof(message), &message) &&
			message.value <= 1 && message.reserved == 0)
		{
			client_allows_kill_feed = message.value != 0;
		}
	}
	else if (header.type == _distributed_message_vehicle_riding_map)
	{
		struct distributed_riding_map_message message;

		if (host_policy_accept(machine_index, data, size, TRUE, sizeof(message), &message) &&
			message.map <= 2 && message.reserved == 0 && message.values.look_carry <= 1)
		{
			vehicle_riding_map_received((short)message.map - 1);
			vehicle_riding_latched_received(&message.values);
		}
	}
}
