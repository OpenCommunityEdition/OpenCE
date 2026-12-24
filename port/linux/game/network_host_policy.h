#ifndef NETWORK_HOST_POLICY_H
#define NETWORK_HOST_POLICY_H
#include "cseries.h"

/* host-replicated per-game policies sent reliably on client ready and when
they change: mouse aim-assist block, shield effects, and vehicle riding map
choice plus latched riding values */

enum
{
	_shield_effects_stock,
	_shield_effects_glow,
	_shield_effects_light_show,
	_shield_effects_overshield,
	_shield_effects_glow_overshield,
	_shield_effects_light_show_overshield,
	/* not synced: each machine draws its own settings' */
	_shield_effects_players,
	NUMBER_OF_SHIELD_EFFECTS
};

void network_host_policy_reset(void);
void network_host_policy_update(void);
void network_host_policy_send(long machine_index);
boolean network_host_policy_handles_message(word const *message, word size);
void network_host_policy_handle_message(long machine_index, word const *message, word size);

boolean network_aim_assist_block_mouse(void);
short network_shield_effects(void);
boolean network_shield_look_allowed(void);
/* whether this machine's players may have the kill feed (display.kill_feed):
in a network game the host's network.kill_feed, else yes */
boolean network_kill_feed_allowed(void);
#endif
