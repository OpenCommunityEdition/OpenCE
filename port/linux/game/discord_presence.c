/*
DISCORD_PRESENCE.C

What Discord shows of the game being played (p2p_set_presence:
port/linux/src/p2p_discord.c), in its two lines, its party's players and its
timer:

- the menus: "In Menus", timed from when they opened;
- a lobby: "Multiplayer - In Lobby" or "Co-op - In Lobby", then the game's
  name and its players (a split screen game: "Split Screen"), timed from
  when it opened;
- a multiplayer game: its gametype on its map ("Team Slayer on Blood
  Gulch"), then the game's name and its players (or "Split Screen"), with
  the time limit's time left, else the time the game has run (the game's own
  time: a game joined in progress shows the host's); over, "Postgame";
- a campaign level, alone or co-op: its name, then "Campaign" or "Co-op" (a
  network co-op game: the game's name and its players) and the difficulty,
  timed from when the level started (a paused or reverted level's timer runs
  on).

A game's and a gametype's names are its host's, shown as streamer mode
shows them. With discord.show_server off, no game's name or players are
shown (nor a hosted game's invite: p2p_discord.c): a multiplayer game shows
"Multiplayer", network co-op "Co-op".
*/

#include "cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "main/main.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_server_manager_internal.h"
#include "tag_files/tag_files.h"
#include "text/unicode.h"
#include "custom_edition_maps.h"
#include "discord_presence.h"
#include "infection.h"
#include "text_filter.h"

#include "../src/p2p.h" /* port/linux/src/p2p.c */

#include <stdio.h>
#include <string.h>

/* menu_functions.c's */
void menus_map_display_name(char const *map_name, wchar_t *text, short size);
/* port/linux/src/port_config.c */
int config_boolean(char const *name);

/* ---------- constants */

enum
{
	UPDATE_INTERVAL_MILLISECONDS = 1000,
	/* a network game's map's name (network_game_map) */
	MAP_NAME_SIZE = 0x80,
	/* (a gametype "on" a map's name fits a line Discord shows whole) */
	MAXIMUM_MAP_TITLE_CHARACTERS = 40,
};

enum
{
	_presence_menus = 0,
	_presence_lobby,
	_presence_game,
	_presence_postgame,
};

/* network_client_manager.c's client state in a game's lobby, the first in
one (its enum is its own: searching and joining come before) */
enum
{
	_presence_client_state_pregame = 2,
};

static char const *const difficulty_names[NUMBER_OF_GAME_DIFFICULTY_LEVELS] =
	{ "Easy", "Normal", "Heroic", "Legendary" };
/* a gametype of no name's, by its game engine */
static char const *const game_engine_names[] =
	{ "", "CTF", "Slayer", "Oddball", "King of the Hill", "Race" };

/* ---------- globals */

static struct
{
	boolean updated;
	unsigned long updated_time;
	/* what is played (_presence_*, on which map) and since when
	(system_milliseconds) */
	short phase;
	char phase_map[MAP_NAME_SIZE];
	unsigned long phase_time;
	/* a map's name as the menus show it, kept: their strings are not loaded
	in every game */
	char title_map[MAP_NAME_SIZE];
	char title[P2P_PRESENCE_TEXT_SIZE];
} discord_presence_globals;

/* ---------- private code */

/* UTF-8 text added to text (of size), whole characters only */
static void text_add(
	char *text,
	int size,
	char const *add)
{
	int length = (int)strlen(text);

	while (*add)
	{
		unsigned char lead = (unsigned char)*add;
		int count = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
		int index;

		for (index = 1; index < count && add[index]; index++)
			;
		if (index < count || length + count >= size)
			break;
		memcpy(text + length, add, (size_t)count);
		length += count;
		add += count;
	}
	text[length] = 0;
}

/* wide text added as UTF-8, up to count characters, control characters
left out */
static void text_add_wide(
	char *text,
	int size,
	wchar_t const *wide,
	int count)
{
	int index;

	for (index = 0; index < count && wide[index]; index++)
	{
		unsigned long character = (unsigned short)wide[index];
		char bytes[4] = { 0 };

		if (character < 0x20 || character == 0x7F || (character >= 0xD800 && character < 0xE000))
			continue;
		if (character < 0x80)
			bytes[0] = (char)character;
		else if (character < 0x800)
		{
			bytes[0] = (char)(0xC0 | (character >> 6));
			bytes[1] = (char)(0x80 | (character & 0x3F));
		}
		else
		{
			bytes[0] = (char)(0xE0 | (character >> 12));
			bytes[1] = (char)(0x80 | ((character >> 6) & 0x3F));
			bytes[2] = (char)(0x80 | (character & 0x3F));
		}
		text_add(text, size, bytes);
	}
}

/* the map's name as the menus show it (kept for the map once they could),
else its level's, else its file's */
static void presence_map_title(
	char const *map_name,
	char *title,
	int size)
{
	wchar_t text[MAXIMUM_MAP_TITLE_CHARACTERS + 1];
	char const *file_name = tag_name_strip_path(map_name);
	short index;

	if (strcmp(discord_presence_globals.title_map, map_name) || !discord_presence_globals.title[0])
	{
		discord_presence_globals.title[0] = 0;
		menus_map_display_name(map_name, text, NUMBEROF(text));
		/* (a name they do not know they show as it is) */
		for (index = 0; text[index] && text[index] == (wchar_t)(unsigned char)map_name[index]; index++)
			;
		if (!text[index] || index == NUMBEROF(text) - 1)
		{
			short display_index = custom_edition_maps_display_index(map_name);
			wchar_t const *name = display_index != NONE ? custom_edition_maps_name(display_index) : NULL;

			text[0] = 0;
			if (name)
			{
				ustrncpy(text, name, NUMBEROF(text) - 1);
				text[NUMBEROF(text) - 1] = 0;
			}
		}
		text_add_wide(discord_presence_globals.title, sizeof(discord_presence_globals.title), text,
			MAXIMUM_MAP_TITLE_CHARACTERS);
		snprintf(discord_presence_globals.title_map, sizeof(discord_presence_globals.title_map), "%s", map_name);
	}
	title[0] = 0;
	if (discord_presence_globals.title[0])
		text_add(title, size, discord_presence_globals.title);
	else
	{
		/* (a network game's: printable ASCII only) */
		for (index = 0; file_name[index] && index < MAXIMUM_MAP_TITLE_CHARACTERS && index < size - 1; index++)
			title[index] = file_name[index] >= 0x20 && file_name[index] < 0x7F ? file_name[index] : '?';
		title[index] = 0;
	}
}

static char const *difficulty_name(
	short difficulty)
{
	return VALID_INDEX(difficulty, NUMBER_OF_GAME_DIFFICULTY_LEVELS) ? difficulty_names[difficulty] : "";
}

/* the seconds since the phase started (on that map), a new one starting it */
static long presence_phase_seconds(
	short phase,
	char const *map_name,
	unsigned long now)
{
	if (phase != discord_presence_globals.phase || strcmp(map_name, discord_presence_globals.phase_map) ||
		!discord_presence_globals.updated)
	{
		discord_presence_globals.phase = phase;
		snprintf(discord_presence_globals.phase_map, sizeof(discord_presence_globals.phase_map), "%s", map_name);
		discord_presence_globals.phase_time = now;
	}
	return (long)((now - discord_presence_globals.phase_time) / 1000);
}

/* the network game this machine hosts or is in (a client looking for one,
or joining it, is in none) */
static struct network_game *presence_network_game(
	void)
{
	struct network_game_server *server = global_network_game_server_get();
	struct network_game_client *client = global_network_game_client_get();
	short state_data;

	if (server)
		return network_game_server_get_game(server);
	if (client && network_game_client_get_state(client, &state_data) >= _presence_client_state_pregame)
		return network_game_client_get_game(client);
	return NULL;
}

/* ---------- public code */

void discord_presence_level_restarted(void)
{
	discord_presence_globals.updated = FALSE;
}

void discord_presence_update(
	boolean main_menu)
{
	struct network_game *game;
	unsigned long now = system_milliseconds();
	char details[P2P_PRESENCE_TEXT_SIZE] = "";
	char state[P2P_PRESENCE_TEXT_SIZE] = "";
	char title[P2P_PRESENCE_TEXT_SIZE];
	int player_count = 0;
	int maximum_player_count = 0;
	long timer_seconds;
	boolean counting_down = FALSE;
	boolean campaign;
	boolean show_server;

	if (discord_presence_globals.updated && now - discord_presence_globals.updated_time < UPDATE_INTERVAL_MILLISECONDS)
		return;
	/* Looking up a map title can open the map catalogue on the first frame. */
	if (!p2p_presence_enabled())
		return;
	game = presence_network_game();
	show_server = config_boolean("discord.show_server") != 0;
	/* (a film, the attract mode's too, plays in the menus) */
	if (game_connection() == _game_connection_film_playback)
	{
		main_menu = TRUE;
		game = NULL;
	}
	if (game && network_game_is_splitscreen_local())
		text_add(state, sizeof(state), "Split Screen");
	else if (game && show_server)
	{
		player_count = game->player_count;
		maximum_player_count = game->maximum_players;
		text_add_wide(state, sizeof(state), game->name, NUMBEROF(game->name));
	}
	/* (network co-op is a game of no game engine's) */
	campaign = game ? !game->variant.game_engine_index : !game_engine_running();

	if (main_menu && !game)
	{
		text_add(details, sizeof(details), "In Menus");
		timer_seconds = presence_phase_seconds(_presence_menus, "", now);
	}
	else if (main_menu)
	{
		/* (a lobby being set up has no gametype yet) */
		text_add(details, sizeof(details), !game->player_count ? "In Lobby" :
			campaign ? "Co-op - In Lobby" : "Multiplayer - In Lobby");
		timer_seconds = presence_phase_seconds(_presence_lobby, "", now);
	}
	else if (campaign)
	{
		char const *map_name = game ? game->map.name : main_get_map_name();

		presence_map_title(map_name, details, sizeof(details));
		/* (a network co-op game's name, as a multiplayer game's, else
		"Co-op") */
		if (!maximum_player_count || !state[0])
		{
			state[0] = 0;
			text_add(state, sizeof(state), game || game_is_cooperative() ? "Co-op" : "Campaign");
		}
		text_add(state, sizeof(state), " - ");
		text_add(state, sizeof(state), difficulty_name(game ? game->difficulty : game_difficulty_level_get()));
		timer_seconds = presence_phase_seconds(_presence_game, map_name, now);
	}
	else
	{
		char const *map_name = game ? game->map.name : main_get_map_name();

		presence_map_title(map_name, title, sizeof(title));
		if (game)
		{
			text_add_wide(details, sizeof(details), game->variant.human_readable_game_description,
				NUMBEROF(game->variant.human_readable_game_description));
			if (!details[0] && VALID_INDEX(game->variant.game_engine_index, NUMBEROF(game_engine_names)))
				text_add(details, sizeof(details), game_engine_names[game->variant.game_engine_index]);
			if (details[0])
				text_add(details, sizeof(details), " on ");
		}
		text_add(details, sizeof(details), title);
		/* (a game whose server is not shown) */
		if (!state[0])
			text_add(state, sizeof(state), "Multiplayer");
		if (!game_engine_in_play())
		{
			state[0] = 0;
			text_add(state, sizeof(state), "Postgame");
			timer_seconds = presence_phase_seconds(_presence_postgame, map_name, now);
		}
		else if (game_variant_options_get()->time_limit > 0 && game_time_initialized())
		{
			/* (Infection's round's time starts after its countdown) */
			long ticks_left = infection_enabled() ? infection_remaining_ticks() :
				game_variant_options_get()->time_limit * 60L * TICKS_PER_SECOND - game_time_get();

			timer_seconds = MAX(ticks_left, 0) / TICKS_PER_SECOND;
			counting_down = TRUE;
			presence_phase_seconds(_presence_game, map_name, now);
		}
		else if (game_time_initialized())
		{
			timer_seconds = game_time_get() / TICKS_PER_SECOND;
			presence_phase_seconds(_presence_game, map_name, now);
		}
		else
			timer_seconds = presence_phase_seconds(_presence_game, map_name, now);
	}

	text_filter_utf8(details);
	text_filter_utf8(state);
	p2p_set_presence(details, state, show_server, player_count, maximum_player_count, timer_seconds, counting_down);
	discord_presence_globals.updated = TRUE;
	discord_presence_globals.updated_time = now;

	return;
}
