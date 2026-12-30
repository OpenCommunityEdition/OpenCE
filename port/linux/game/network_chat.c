/*
NETWORK_CHAT.C

The text chat of network games (port/linux/NETCODE.md), as the PC version
had it: T (controls.chat) starts a line to everyone, Y (controls.team_chat)
one to the player's team; Tab, while typing, turns it to everyone, the team
or the vehicle in turn; Enter sends it, Escape lets it go. A controller's
D-pad Up (a browser's touch controls' too) opens an on-screen keyboard
instead, whose keys the stick moves through and A types, a tap types (the
touchscreen), and the controller then drives nothing else (xinput_sdl.c's
halo_chat_pad_buttons, halo_chat_taps). On Android the touch controls'
D-pad Up brings up Android's own keyboard instead
(halo_chat_system_keyboard), whose keys come as a keyboard's; back or a tap
elsewhere lets the line go, and the touch controls hide meanwhile, as for
the chat's keyboard. The lines are
drawn above the motion sensor, at half the HUD font's size, each with its
player's name in their team's colour, the host's name white, wrapped to a
column a little over half the view wide, and fade after a while; where the
motion sensor is not drawn
(its player dead), where it was last drawn in a view of that size. While a
line is typed, Page Up and Page Down (and the mouse wheel) scroll back through
the last CHAT_MAXIMUM_LINES. Where the touch controls hold the bottom left
(Android, and a browser whose touch controls are used), they go at the top
left under the weapon's panel, the newest highest, at the font's own size. Each local player's view shows the lines that
player hears; the first local player types, and their view shows the line
being typed (its end, when it is wider than the column). No line is typed or
shown in a menu, a cinematic, or while the HUD is hidden (in network co-op,
only in a menu: the players talk through the cinematics, the lines clear of
the letterbox's bars), but for the screens between a network game's rounds
(below). The lines are let go when this machine leaves the network game.

Between rounds the players talk too: at the carnage report after a round,
and in the network game's lobby (its menus over the main menu's scene, the
map vote's among them) until the next round starts. There, where no HUD is
drawn, the lines are drawn over the screen in the menus' small font, at the
left of the menus' 640 by 480, rising from just above their row of buttons
(with the touch controls, while Android's keyboard is up, at the top left,
the newest highest); only the keyboard's T and Y begin a line in the lobby,
where the controller's D-pad moves through the menus (and not while a text
field is typed), and Tab turns a line to everyone or the team, as no one
rides a vehicle there. On the player list and map vote the last four rows
stay visible. Page Up, Page Down, a wheel or a drag scroll them there even
when no one is typing. At the carnage report a controller's D-pad Up opens
the on-screen keyboard as in a round, and on Android its CHAT button
(touch_postgame.c) Android's keyboard. In the lobby no player of the round
is there, only the network game's list of them: a line is said by its
player's place in that list (the host checks that it is one of the
sender's machine's), and goes in kinds of its own
(_distributed_message_lobby_chat_up, _down and _config), which a build
without them drops, as it drops the round's (so its players neither see nor
send lines in the lobby). A client takes the lobby's lines only once the
host has sent it the chat settings there: until then (from a host without
the lobby's chat, never) its line is refused with "Waiting for host chat
settings".

A client sends its line to the host (_distributed_message_chat_up,
reliably), which takes it only from the client's own stream, from one of
that machine's players, at most CHAT_BURST lines at once and one each
CHAT_REFILL_MILLISECONDS after (a machine new to its slot starting afresh),
its text checked as UTF-8 ("|", which the game's text drawing takes
for the start of a code, becomes "?"). The host
sends it on to every machine that hears it (_distributed_message_chat_down,
reliably): all of them, a team's line only those with a player of the
team (every machine in a game without teams), and a vehicle's line only
those with a player riding in the vehicle the sender rides in (the
outermost: a vehicle on another's back is its), whatever the map's vehicles
are, and the sender's own. A client shows only what the
host sends, its own lines too, so every machine shows the same lines in the
same order; it takes the host's lines and settings only over the host's
connection's stream, which no other machine can send as the host. A build
without the chat drops the three kinds as unknown: its players neither send
nor see lines.

The host's settings (network.text_chat: on, links allowed, or off) go to
every client (_distributed_message_chat_config), in every game: a private
or LAN one, a public one a player hosts and a dedicated server's alike. A
line they refuse is refused by its sender's machine and again by the host,
which tells the sender why; a client without them (from a host without the
chat) has the chat off. display.text_chat hides the chat on this machine.

The host may type "/mute <player> [minutes]" (20 when it gives none, a day
at most) or "/unmute <player>", the player as the console's kick finds one
(the whole name in either case, else the one it begins). It keeps the mute
by the player's name, in either case (the host keeps players' names apart
in either case), which then sends no line further than the host till
the minutes are up (or the host unmutes it) and is told for how long; every
machine is told of each mute and unmute, a line of the host's alone in the
chat (_chat_line_notice_bit). A client's /mute is not sent: only the host
mutes.

A dedicated server takes a player's "!switch" or "!team" (the whole line)
as their asking to change teams (server_team_switch.c): the line is sent on
to no one, and the host's notices say what came of it.

A dedicated server's OP (server_commands.c) is a player who said "!op <code>",
a line sent on to no one: that player alone, not another on their machine. An OP's lines are their own, "[OP] " before the
text ("Guven: [OP] hello"), heard on their channel and muted as anyone's; the
host refuses the line of a player who is no OP and whose name has "[OP]" in it
or whose line starts with it.

A player's "!help" is sent on to no one, muted or not: the host answers them
alone with the chat's commands they can use in its game (chat_help_lines),
an OP's commands to an OP alone, and "!op" to no one. An older host says it
as a line.
*/

#include "controller_remap.h"
#include "cseries.h"
#include "cseries/errors.h"
#include "memory/data.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "bots.h"
#include "input/input.h"
#include "interface/hud.h"
#include "interface/hud_draw.h"
#include "interface/hud_messaging.h"
#include "interface/ui_widget.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "objects/objects.h"
#include "cutscene/cinematics.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_server_manager.h"
#include "networking/network_server_manager_internal.h"
#include "network_distributed.h"
#include "network_votekick.h"
#include "network_voice.h"
#include "network_chat.h"
#include "network_coop.h"
#include "text_filter.h"
#include "touch_postgame.h"
#include "halo_keyboard.h"
#include "server_director.h"
#include "server_team_switch.h"

#include <stdio.h>

/* the platform layer's */
unsigned long system_milliseconds(void);
int platform_clipboard_get(char *text, int size);
/* port_config.c's */
int config_boolean(const char *name);
const char *config_string(const char *name);
unsigned long config_changes(void);
/* server_mode.c's: a dedicated server (halo --server) */
int halo_server_mode(void);
void platform_log(char const *format, ...);
/* the machine this game is played on (network_game_globals.c) */
short network_game_client_get_local_machine_index(void);
/* the netcode's lobby messages, reliably over the sender's connection
(network_game_globals.c, network_server_message_handler.c) */
boolean network_distributed_client_send_reliably(void *message, word size);
boolean network_distributed_server_send_to_machine_reliably(long machine_index, void *message, word size);

/* ---------- constants */

enum
{
	/* a line's text, with its end */
	CHAT_TEXT_SIZE = 64,
	/* a player's name, with its end */
	CHAT_NAME_SIZE = 12,
	/* the lines "!help" answers with, at most (chat_help_lines) */
	CHAT_HELP_LINES = 7,
	/* the lines kept (Page Up scrolls back through them while a line is
	typed), and the rows of them shown at once (a line wraps) */
	CHAT_MAXIMUM_LINES = 64,
	CHAT_LINES_SHOWN = 6,
	/* ... in a view of split screen */
	CHAT_LINES_SHOWN_SPLIT = 3,
	/* the rows a line wraps to, at most, and the column's width, in hundredths
	of the view's (clear of the on-screen keyboard at the bottom right) */
	CHAT_LINE_ROWS = 3,
	CHAT_COLUMN_PERCENT = 55,
	/* the lines Page Up and Page Down scroll by (the mouse wheel, one a notch) */
	CHAT_PAGE_LINES = 3,
	/* a view whose HUD has drawn no motion sensor: about where it would be,
	in the HUD's units (480 high, before its scale), from the view's bottom
	left */
	CHAT_FALLBACK_LEFT_UNITS = 24,
	CHAT_FALLBACK_BOTTOM_UNITS = 110,
	/* a line shown, then faded out */
	CHAT_LINE_MILLISECONDS = 10000,
	CHAT_FADE_MILLISECONDS = 1000,
	/* the host: the lines a machine sends at once, and the time it gains
	another in */
	CHAT_BURST = 5,
	CHAT_REFILL_MILLISECONDS = 1500,
	MAXIMUM_CHAT_MACHINES = HALO_PORT_MAXIMUM_NETWORK_MACHINES,
	/* the caret's half period while typing */
	CHAT_CARET_MILLISECONDS = 500,
	/* with the touch controls: the top of the lines, in the HUD's units (480
	high, before its scale), below the tallest weapon's panel at the top left */
	CHAT_TOP_UNITS = 60,
	/* with the touch controls: the rows shown at once there, the one being
	typed among them (a fifth would reach the tops of their Up and Fire) */
	CHAT_LINES_SHOWN_ANDROID = 4,
	/* ... and the fewest, where the HUD's messages take the rest's place */
	CHAT_LINES_SHOWN_ANDROID_LEAST = 2,
	/* a key's Ctrl (struct key_stroke's modifier_flags: menu_functions.c's) */
	CHAT_KEY_MODIFIER_CONTROL_BIT = 1,
	/* the host: its chat settings sent again this often (to a machine that
	joined since) */
	CHAT_CONFIG_MILLISECONDS = 3000,
	/* the host's /mute: the minutes when it gives none, and the most (a day) */
	CHAT_MUTE_DEFAULT_MINUTES = 20,
	CHAT_MUTE_MAXIMUM_MINUTES = 1440,
	CHAT_MILLISECONDS_PER_MINUTE = 60000,
	/* the players muted at once */
	CHAT_MAXIMUM_MUTES = MAXIMUM_TRACKED_PLAYERS,
	/* (chat_name_match) a name more than one player's begins with */
	CHAT_NAME_AMBIGUOUS = -2,
	/* the on-screen keyboard: its columns, and its rows (the last of wide
	keys, each CHAT_KEYBOARD_WIDE_COLUMNS of the columns) */
	CHAT_KEYBOARD_COLUMNS = 10,
	CHAT_KEYBOARD_ROWS = 5,
	CHAT_KEYBOARD_WIDE_COLUMNS = 2,
	/* a direction held: the key moves once, then again after the first
	delay and at each repeat */
	CHAT_KEYBOARD_REPEAT_FIRST_MILLISECONDS = 350,
	CHAT_KEYBOARD_REPEAT_MILLISECONDS = 120,
	/* its width, in hundredths of the window's: at the bottom right, clear
	of the lines above the motion sensor; on Android at the bottom in the
	middle, between the touch controls (the lines are at the top left) */
	CHAT_KEYBOARD_WIDTH_PERCENT = 40,
	CHAT_KEYBOARD_WIDTH_PERCENT_ANDROID = 36,
	/* between rounds (network_chat_draw_screen), in the menus' 640 by 480:
	the column's left and right, left of the menus' buttons at the bottom
	right; the bottom of the lines, under the menus' line above the buttons;
	with the touch controls while typing, the top of the lines, under the
	screen's title and its line; and the rows shown at once, the one being
	typed among them */
	CHAT_SCREEN_WIDTH = 640,
	CHAT_SCREEN_HEIGHT = 480,
	CHAT_SCREEN_LEFT = 16,
	CHAT_SCREEN_RIGHT = 244,
	CHAT_SCREEN_BOTTOM = 476,
	/* ... above the carnage report's buttons on a touchscreen
	(touch_postgame.c's, from 396) */
	CHAT_SCREEN_BOTTOM_TOUCH_BUTTONS = 392,
	CHAT_SCREEN_TOP = 76,
	CHAT_LINES_SHOWN_SCREEN = 4,
	CHAT_LOBBY_LEFT = 20,
	CHAT_LOBBY_TOP = 410,
	CHAT_LOBBY_BOTTOM = 474,
	CHAT_LOBBY_ROW_HEIGHT = 15,
};

/* the lines' size, of the HUD font's: laid out at its size, then drawn scaled
about the column's corner (not with the touch controls, on a phone's screen) */
#define CHAT_TEXT_SCALE 0.5f
/* ... and between rounds, of the menus' small font's */
#define CHAT_SCREEN_TEXT_SCALE 0.8f

/* the on-screen keyboard's last row's wide keys */
enum
{
	_chat_key_shift,
	_chat_key_symbols,
	_chat_key_space,
	_chat_key_delete,
	_chat_key_send,
	NUMBER_OF_CHAT_WIDE_KEYS
};

/* the line's flags */
enum
{
	/* to the sender's team alone */
	_chat_line_team_bit,
	/* to those in the sender's vehicle alone */
	_chat_line_vehicle_bit,
	/* the host's notice (a mute's): its text alone, from no player */
	_chat_line_notice_bit,
	/* the sender is a person on the machine running the game. the host
	sets it when it sends the line on. a name so marked is drawn white */
	_chat_line_host_bit,
};

/* the host's chat settings' flags (_distributed_message_chat_config) */
enum
{
	/* its players may chat */
	_chat_config_allowed_bit,
	/* their lines may have links */
	_chat_config_links_bit,
	/* pad[0] is the machine running the game. a build that does not set
	this leaves that byte 0, which is that machine when it joined first */
	_chat_config_host_machine_bit,
	/* this host accepts UTF-8 even when advertising a legacy version */
	_chat_config_utf8_bit,
};

/* who a line is to (network_chat.h's _chat_channel_*) */

/* a line's colour: its sender's team's, or a notice's */
enum
{
	_chat_color_red,
	_chat_color_blue,
	_chat_color_notice,
	/* a person on the machine running the game */
	_chat_color_host,
};

/* what a typed line asks (chat_command_parse) */
enum
{
	/* nothing: it is said */
	_chat_command_none,
	_chat_command_mute,
	_chat_command_unmute,
	/* /mute or /unmute without a player, or a mute of no minutes */
	_chat_command_usage,
};

/* ---------- structures */

/* a line: up, the sender as it says (one of its machine's players); down,
the sender as the host found it */
struct distributed_chat_line
{
	/* the sender (absolute index) */
	byte player_index;
	byte flags;
	byte pad[2];
	char text[CHAT_TEXT_SIZE];
};

typedef char distributed_chat_line_size_assert[sizeof(struct distributed_chat_line) == 68 ? 1 : -1];

/* a message of one line */
struct chat_message
{
	struct distributed_message_header header;
	struct distributed_chat_line line;
};

/* the host's chat settings */
struct distributed_chat_config
{
	byte flags;
	byte pad[3];
};

typedef char distributed_chat_config_size_assert[sizeof(struct distributed_chat_config) == 4 ? 1 : -1];

/* the host: a machine's lines allowed (chat_rate_take) */
struct chat_rate
{
	boolean started;
	short tokens;
	/* (system_milliseconds) when the last token came, or the bucket was last full */
	unsigned long refilled;
};

/* the host: a player muted, by name (one who leaves and joins again under
it still is), till its minutes are up */
struct chat_mute
{
	boolean active;
	char name[CHAT_NAME_SIZE];
	/* (system_milliseconds) */
	unsigned long started;
	unsigned long milliseconds;
};

/* a line shown */
struct chat_line
{
	wchar_t name[CHAT_NAME_SIZE];
	char text[CHAT_TEXT_SIZE];
	short color;
	short channel;
	/* the local players who hear it, a bit for each (their views show it) */
	short hearers;
	/* (system_milliseconds) */
	unsigned long time;
};

/* ---------- globals */

/* the lines, the newest at chat_newest_line */
static struct chat_line chat_lines[CHAT_MAXIMUM_LINES];
static short chat_line_count;
static short chat_newest_line;
/* while a line is typed: the newest lines scrolled past (Page Up), 0 for
none */
static short chat_scroll;

/* the history can end partway through a wrapped message. Zero messages
and zero rows follow new arrivals even when typing ends */
static struct
{
	short messages, rows;
	short steps;
	short shown, width;
	short skipped, total;
	unsigned long settings;
} chat_history;

/* the line typed */
static struct
{
	boolean active;
	short channel, controller;
	long player;
	boolean physical;
	/* typed on the system's keyboard (Android's), not the chat's own */
	boolean system_keyboard;
	char text[CHAT_TEXT_SIZE];
} chat_input;

/* the keyboard's chat actions held last frame (a press starts a line) */
static unsigned long chat_actions_held;

/* the on-screen keyboard, for a controller (D-pad Up opens it) and the
touchscreen (its keys tapped) */
static struct
{
	boolean open;
	unsigned long opening_buttons;
	/* the key picked */
	short row;
	short column;
	/* capitals; the symbols' page */
	boolean shift;
	boolean symbols;
	/* the controller's buttons last frame (a press acts), and (system_
	milliseconds) when a held direction moves the key again */
	unsigned long held;
	unsigned long repeat_at;
	/* where its keys were last drawn, in thousandths of the window across
	and down (a tap's place: halo_chat_taps) */
	boolean drawn;
	short left;
	short top;
	short right;
	short bottom;
} chat_keyboard;

/* its keys' characters but the last row's, the letters' and the symbols' */
static char const *const chat_keyboard_letters[CHAT_KEYBOARD_ROWS - 1] =
	{ "1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.?" };
/* (no "|": chat_text_clean) */
static char const *const chat_keyboard_symbols[CHAT_KEYBOARD_ROWS - 1] =
	{ "1234567890", "!@#$%^&*()", "-_=+[]{};:", "\"'<>/\\?~,." };

/* the host's */
static struct chat_rate chat_rates[MAXIMUM_CHAT_MACHINES];
static struct chat_mute chat_mutes[CHAT_MAXIMUM_MUTES];

/* the host's chat settings: a client's as the host last sent them (none
till it does, as from a host without the chat); the host's own as it last
sent them */
static struct
{
	boolean known;
	byte flags;
	/* (the host, system_milliseconds) */
	unsigned long sent;
	/* the machine running the game, once its settings have named it */
	boolean host_named;
	short host_machine;
	/* (a client) the settings came in the lobby too: the host has the
	lobby's chat (_distributed_message_lobby_chat_config) */
	boolean lobby_known;
} chat_config;

/* (the host, in the lobby) its chat settings as it last sent them to every
machine, and when; the machines told since they came */
static struct
{
	boolean sent;
	byte flags;
	unsigned long sent_at;
	boolean told[MAXIMUM_CHAT_MACHINES];
} chat_lobby_config;

/* each local player's motion sensor as last drawn (the window's units),
whether it has been, and the size of the view and the local players then: its
place in the HUD while they stay, drawn or not (a dead player's is not) */
static struct
{
	boolean valid;
	short left;
	short top;
	short view_width;
	short view_height;
	short players;
} chat_motion_sensors[MAXIMUM_LOCAL_PLAYERS];

/* whether this machine is in a network game, its rounds and the lobby
between them (the lines of the last are let go as the next is joined) */
static boolean chat_in_game;

/* throttle the chat availability notice when D-pad Up is held */
static unsigned long chat_off_noticed_at;
static boolean chat_off_noticed;

/* ---------- the rules (pure: tools/harness/tests/chat_logic.c) */

/* the size of a complete UTF-8 character, or zero for an invalid sequence */
static short chat_utf8_character(char const *source, long available, unsigned long *code)
{
	unsigned char const *bytes = (unsigned char const *)source;
	unsigned long value;
	unsigned long minimum;
	short size, index;

	if (available <= 0)
		return 0;
	value = bytes[0];
	if (value < 0x80)
	{
		*code = value;
		return 1;
	}
	if (value >= 0xC2 && value <= 0xDF)
	{
		size = 2;
		minimum = 0x80;
		value &= 0x1F;
	}
	else if (value >= 0xE0 && value <= 0xEF)
	{
		size = 3;
		minimum = 0x800;
		value &= 0x0F;
	}
	else if (value >= 0xF0 && value <= 0xF4)
	{
		size = 4;
		minimum = 0x10000;
		value &= 0x07;
	}
	else
		return 0;
	if (available < size)
		return 0;
	for (index = 1; index < size; index++)
	{
		if ((bytes[index] & 0xC0) != 0x80)
			return 0;
		value = (value << 6) | (bytes[index] & 0x3F);
	}
	if (value < minimum || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
		return 0;
	*code = value;
	return size;
}

/* the renderer treats '|' as markup; a chat line also has no controls,
explicit line breaks or directional formatting */
static boolean chat_text_character_allowed(unsigned long code)
{
	return code >= ' ' && code != '|' && !(code >= 0x7F && code <= 0x9F) &&
		!(code >= 0x2028 && code <= 0x202E) && !(code >= 0x2066 && code <= 0x2069) &&
		code != 0x061C && code != 0x200E && code != 0x200F;
}

/* a whole line from a bounded source, with invalid text replaced and
spaces trimmed; the limit is in bytes, without splitting a character */
static short chat_text_clean(
	char *destination,
	char const *source,
	short source_size)
{
	short length = 0;
	short index;

	for (index = 0; index < source_size && source[index] && length < CHAT_TEXT_SIZE - 1;)
	{
		unsigned long code;
		short size = chat_utf8_character(source + index, source_size - index, &code);

		if (!size || !chat_text_character_allowed(code))
			destination[length++] = '?';
		else if (code != ' ' || length)
		{
			if (size > CHAT_TEXT_SIZE - 1 - length)
				break;
			csmemcpy(destination + length, source + index, size);
			length += size;
		}
		index += size ? size : 1;
	}
	while (length > 0 && destination[length - 1] == ' ')
		length--;
	destination[length] = 0;
	return length;
}

/* A legacy line never grows. Use one replacement per character, not one
per byte. The common smileys fit in fewer bytes than their UTF-8 forms. */
static boolean chat_ascii_line(char *destination, char const *source)
{
	long remaining = (long)csstrlen(source);
	long length = 0;
	boolean changed = FALSE;

	while (remaining && length < CHAT_TEXT_SIZE - 1)
	{
		unsigned long code;
		short size = chat_utf8_character(source, remaining, &code);
		char const *replacement = "?";

		if (!size)
		{
			size = 1;
			code = 0xFFFD;
		}
		if (code < 0x80)
			destination[length++] = (char)code;
		else
		{
			changed = TRUE;
			switch (code)
			{
			case 0x1F600: case 0x1F603: case 0x1F604: replacement = ":D"; break;
			case 0x1F642: case 0x1F60A: replacement = ":)"; break;
			case 0x1F44D: replacement = "+1"; break;
			case 0x2764: replacement = "<3"; break;
			case 0xFE0F: replacement = ""; break;
			}
			while (*replacement && length < CHAT_TEXT_SIZE - 1)
				destination[length++] = *replacement++;
		}
		source += size;
		remaining -= size;
	}
	destination[length] = 0;
	return changed;
}

/* typed or pasted text, with disallowed characters left out */
static void chat_text_append(
	char *text,
	char const *typed)
{
	short length = (short)csstrlen(text);
	long available = csstrlen(typed);

	while (available && length < CHAT_TEXT_SIZE - 1)
	{
		unsigned long code;
		short size = chat_utf8_character(typed, available, &code);

		if (size && chat_text_character_allowed(code))
		{
			if (size > CHAT_TEXT_SIZE - 1 - length)
				break;
			csmemcpy(text + length, typed, size);
			length += size;
		}
		typed += size ? size : 1;
		available -= size ? size : 1;
	}
	text[length] = 0;
}

/* whether a machine may send a line now (now: system_milliseconds), and it
counted: CHAT_BURST at once, and one more each CHAT_REFILL_MILLISECONDS
since the last came (or since the bucket was last full) */
static boolean chat_rate_take(
	struct chat_rate *rate,
	unsigned long now)
{
	unsigned long gained;

	if (!rate->started)
	{
		rate->started = TRUE;
		rate->tokens = CHAT_BURST;
		rate->refilled = now;
	}
	gained = (now - rate->refilled) / CHAT_REFILL_MILLISECONDS;
	if (gained > 0)
	{
		rate->tokens = (short)MIN((unsigned long)CHAT_BURST, rate->tokens + gained);
		rate->refilled += gained * CHAT_REFILL_MILLISECONDS;
	}
	/* (full: the next token comes a whole period after one is spent) */
	if (rate->tokens >= CHAT_BURST)
		rate->refilled = now;
	if (rate->tokens <= 0)
		return FALSE;
	rate->tokens--;
	return TRUE;
}

/* whether a listener hears a line of a channel: one to everyone; a team's
by the same team, or by everyone in a game without teams; a vehicle's by
those riding in the vehicle the sender rides in (NONE: none), none when the
sender rides in none (the sender sees their own lines whatever this says) */
static boolean chat_hears(
	short channel,
	boolean has_teams,
	long sender_team,
	long listener_team,
	long sender_vehicle,
	long listener_vehicle)
{
	switch (channel)
	{
	case _chat_channel_team:
		return !has_teams || sender_team == listener_team;
	case _chat_channel_vehicle:
		return sender_vehicle != NONE && sender_vehicle == listener_vehicle;
	default:
		return TRUE;
	}
}

/* a line's channel from its flags, and back */
static short chat_channel_from_flags(
	byte flags)
{
	if (TEST_FLAG(flags, _chat_line_vehicle_bit))
		return _chat_channel_vehicle;
	return TEST_FLAG(flags, _chat_line_team_bit) ? _chat_channel_team : _chat_channel_everyone;
}

static byte chat_channel_flags(
	short channel)
{
	if (channel == _chat_channel_vehicle)
		return (byte)FLAG(_chat_line_vehicle_bit);
	return channel == _chat_channel_team ? (byte)FLAG(_chat_line_team_bit) : 0;
}

/* how much of a line shows at its age (milliseconds): all of it for a while,
then fading out; all the lines kept while a line is typed */
static real chat_line_alpha(
	unsigned long age,
	boolean typing)
{
	if (typing || age < CHAT_LINE_MILLISECONDS)
		return 1.0f;
	if (age >= CHAT_LINE_MILLISECONDS + CHAT_FADE_MILLISECONDS)
		return 0.0f;
	return 1.0f - (real)(age - CHAT_LINE_MILLISECONDS) / (real)CHAT_FADE_MILLISECONDS;
}

static char chat_lower(
	char character)
{
	return character >= 'A' && character <= 'Z' ? (char)(character - 'A' + 'a') : character;
}

/* what follows a command's word (lower case) at the start of a line, in
either case, after its spaces; NULL when the line does not start with it
(a word of its own: "/muted" is not "/mute") */
static char const *chat_command_word(
	char const *text,
	char const *word)
{
	short index;

	for (index = 0; word[index]; index++)
	{
		if (chat_lower(text[index]) != word[index])
			return NULL;
	}
	if (text[index] && text[index] != ' ')
		return NULL;
	while (text[index] == ' ')
		index++;
	return text + index;
}

/* whether a line (chat_text_clean's) is a dedicated server's player's team
change, "!switch" or "!team" and nothing more, in either case (one with more
is said: "!team push" is talk) */
static boolean chat_team_switch_command(
	char const *text)
{
	char const *rest = chat_command_word(text, "!switch");

	if (!rest)
		rest = chat_command_word(text, "!team");
	return rest && !*rest;
}

/* what a typed line (chat_text_clean's) asks: "/mute <player> [minutes]" or
"/unmute <player>", the word in either case; the player's name as typed (at
most name_size with its end: it may have spaces) and the minutes (a mute's
last word when all digits after a name; CHAT_MUTE_DEFAULT_MINUTES when it
gives none, CHAT_MUTE_MAXIMUM_MINUTES at most); _chat_command_none for any
other line, said as it is */
static short chat_command_parse(
	char const *text,
	char *name,
	short name_size,
	short *minutes)
{
	char const *rest;
	short command;
	short length;
	short last_word;
	short index;

	name[0] = 0;
	*minutes = CHAT_MUTE_DEFAULT_MINUTES;
	if ((rest = chat_command_word(text, "/mute")) != NULL)
		command = _chat_command_mute;
	else if ((rest = chat_command_word(text, "/unmute")) != NULL)
		command = _chat_command_unmute;
	else
		return _chat_command_none;
	length = (short)csstrlen(rest);
	for (last_word = length; last_word > 0 && rest[last_word - 1] != ' '; last_word--)
		;
	if (command == _chat_command_mute && last_word > 0 && last_word < length)
	{
		long typed_minutes = 0;

		for (index = last_word; index < length && rest[index] >= '0' && rest[index] <= '9'; index++)
			typed_minutes = MIN(typed_minutes * 10 + (rest[index] - '0'), (long)CHAT_MUTE_MAXIMUM_MINUTES);
		if (index == length)
		{
			if (typed_minutes == 0)
				return _chat_command_usage;
			*minutes = (short)typed_minutes;
			for (length = last_word; length > 0 && rest[length - 1] == ' '; length--)
				;
		}
	}
	for (index = 0; index < length && index < name_size - 1; index++)
		name[index] = rest[index];
	name[index] = 0;
	return index ? command : _chat_command_usage;
}

/* the player a typed name means among the players' names (ASCII; "" where
there is no player), as the console's kick and ban find one
(network_server_manager.c): the one of that name, in either case, else the
one whose name begins with it; NONE for none, CHAT_NAME_AMBIGUOUS for more
than one */
static short chat_name_match(
	char const *typed,
	char const (*names)[CHAT_NAME_SIZE],
	short count)
{
	short exact_index = NONE;
	short exact_count = 0;
	short begins_index = NONE;
	short begins_count = 0;
	short index;

	for (index = 0; typed[0] && index < count; index++)
	{
		char const *name = names[index];
		short length;

		/* (a name's end differs from any character typed: never read past it) */
		for (length = 0; typed[length] && chat_lower(name[length]) == chat_lower(typed[length]); length++)
			;
		if (typed[length])
			continue;
		begins_index = index;
		begins_count++;
		if (!name[length])
		{
			exact_index = index;
			exact_count++;
		}
	}
	if (exact_count == 1)
		return exact_index;
	if (exact_count > 1 || begins_count > 1)
		return CHAT_NAME_AMBIGUOUS;
	return begins_index;
}

/* whether two names (ASCII) are the same in either case, as the host keeps
players' names apart (network_server_message_handler.c): "Bob" muted, "bob"
is */
static boolean chat_names_equal(
	char const *a,
	char const *b)
{
	short index;

	for (index = 0; chat_lower(a[index]) == chat_lower(b[index]); index++)
	{
		if (!a[index])
			return TRUE;
	}
	return FALSE;
}

/* the minutes a mute has left at now (system_milliseconds), the one begun
counted whole; 0 once it has run out, when it is let go */
static short chat_mute_minutes_left(
	struct chat_mute *mute,
	unsigned long now)
{
	unsigned long elapsed = now - mute->started;

	if (!mute->active)
		return 0;
	if (elapsed >= mute->milliseconds)
	{
		mute->active = FALSE;
		return 0;
	}
	return (short)((mute->milliseconds - elapsed + CHAT_MILLISECONDS_PER_MINUTE - 1) / CHAT_MILLISECONDS_PER_MINUTE);
}

/* the mute of a player's name (in either case), while it runs; NULL */
static struct chat_mute *chat_mute_find(
	struct chat_mute *mutes,
	short count,
	char const *name,
	unsigned long now)
{
	short index;

	for (index = 0; index < count; index++)
	{
		if (chat_mute_minutes_left(&mutes[index], now) && chat_names_equal(mutes[index].name, name))
			return &mutes[index];
	}
	return NULL;
}

/* a player's name muted for minutes from now: its mute again if it has one,
else one run out; FALSE when every one is held */
static boolean chat_mute_set(
	struct chat_mute *mutes,
	short count,
	char const *name,
	short minutes,
	unsigned long now)
{
	struct chat_mute *mute = chat_mute_find(mutes, count, name, now);
	short index;

	for (index = 0; !mute && index < count; index++)
	{
		if (!chat_mute_minutes_left(&mutes[index], now))
			mute = &mutes[index];
	}
	if (!mute)
		return FALSE;
	mute->active = TRUE;
	csstrncpy(mute->name, name, CHAT_NAME_SIZE - 1);
	mute->name[CHAT_NAME_SIZE - 1] = 0;
	mute->started = now;
	mute->milliseconds = (unsigned long)minutes * CHAT_MILLISECONDS_PER_MINUTE;
	return TRUE;
}

/* the minutes in a notice: "5 minutes", "1 minute" */
static char const *chat_minutes_plural(
	short minutes)
{
	return minutes == 1 ? "" : "s";
}

/* the character of an on-screen keyboard's key (rows: its page's characters,
but the last row's), a letter in capitals with shift; 0 for a key of the
last row, or none */
static char chat_keyboard_character(
	char const *const *rows,
	short row,
	short column,
	boolean shift)
{
	char character;

	if (row < 0 || row >= CHAT_KEYBOARD_ROWS - 1 || column < 0 || column >= CHAT_KEYBOARD_COLUMNS)
		return 0;
	character = rows[row][column];
	if (shift && character >= 'a' && character <= 'z')
		character = (char)(character - 'a' + 'A');
	return character;
}

/* the on-screen keyboard's key picked moved by rows down and columns right,
round its edges; on the last row a column is its wide key's first */
static void chat_keyboard_move(
	short *row,
	short *column,
	short rows_down,
	short columns_right)
{
	short width;

	*row = (short)((*row + rows_down % CHAT_KEYBOARD_ROWS + CHAT_KEYBOARD_ROWS) % CHAT_KEYBOARD_ROWS);
	width = *row == CHAT_KEYBOARD_ROWS - 1 ? CHAT_KEYBOARD_WIDE_COLUMNS : 1;
	*column = (short)(*column - *column % width);
	*column = (short)((*column + columns_right * width % CHAT_KEYBOARD_COLUMNS + CHAT_KEYBOARD_COLUMNS) %
		CHAT_KEYBOARD_COLUMNS);
}

/* the on-screen keyboard's key at a place in it (0 to 1 across and down);
FALSE outside it */
static boolean chat_keyboard_key_at(
	real x,
	real y,
	short *row,
	short *column)
{
	if (x < 0.0f || x >= 1.0f || y < 0.0f || y >= 1.0f)
		return FALSE;
	*row = (short)(y * CHAT_KEYBOARD_ROWS);
	*column = (short)(x * CHAT_KEYBOARD_COLUMNS);
	if (*row == CHAT_KEYBOARD_ROWS - 1)
		*column = (short)(*column - *column % CHAT_KEYBOARD_WIDE_COLUMNS);
	return TRUE;
}

static boolean chat_alphanumeric(
	char character)
{
	return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
}

/* how a top-level domain after a name and a dot counts (chat_text_has_link;
letters: count of them, lower case): 2 always ("discord.gg", "example.com");
1, a word as well ("me", "to", "is"), only with a path, a port or another
domain after it ("youtu.be/x", "t.co/x", "example.co.uk"), as "go.to" and
"he.is" are slips of typing; 0 for none */
static short chat_link_domain(
	char const *letters,
	short count)
{
	static char const *const domains[] =
	{
		"com", "net", "org", "gg", "io", "tv", "uk", "ru", "de", "fr", "nl", "eu", "info", "biz", "xyz", "ly", "app",
		"dev", "cc", "ca", "au", "stream", "shop", "site", "online", "club", "gl", "ws", "cn", "jp", "kr", "br", "es",
		"pl", "se", "tk", "icu", "vip", "edu", "gov", "mil", "ai", "sh", "fm", "gd", "im", "st", "su",
	};
	static char const *const words[] =
		{ "me", "us", "to", "co", "be", "in", "is", "it", "fun", "top", "win", "pro", "lol", "live", "link", "int" };
	short index;

	for (index = 0; index < (short)NUMBEROF(domains); index++)
	{
		if ((short)csstrlen(domains[index]) == count && !strncmp(letters, domains[index], count))
			return 2;
	}
	for (index = 0; index < (short)NUMBEROF(words); index++)
	{
		if ((short)csstrlen(words[index]) == count && !strncmp(letters, words[index], count))
			return 1;
	}
	return 0;
}

/* whether a line (chat_text_clean's) has a link, in either case: a scheme
("http://", any "://"), "www.", an address of four numbers, or a name and a
top-level domain (chat_link_domain), its dots also written "(dot)", "[dot]",
"{dot}", "(.)", "[.]" or " dot " (before a domain that is no word: "polka
dot me" is none), with spaces about them or not, or with spaces both sides
("example . com") */
static boolean chat_text_has_link(
	char const *text)
{
	static char const *const dots[] = { "(dot)", "[dot]", "{dot}", "(.)", "[.]", " dot " };
	char line[CHAT_TEXT_SIZE];
	short length = 0;
	short index;

	/* (in lower case, each dot written out a dot, without the spaces about it) */
	for (index = 0; text[index] && length < CHAT_TEXT_SIZE - 1;)
	{
		short dot;
		short at = 0;

		for (dot = 0; dot < (short)NUMBEROF(dots); dot++)
		{
			for (at = 0; dots[dot][at] && chat_lower(text[index + at]) == dots[dot][at]; at++)
				;
			if (!dots[dot][at])
				break;
		}
		if (dot < (short)NUMBEROF(dots) && dots[dot][0] == ' ')
		{
			char letters[8];
			short count;

			for (count = 0; count < (short)sizeof(letters) && chat_lower(text[index + at + count]) >= 'a' &&
				chat_lower(text[index + at + count]) <= 'z'; count++)
			{
				letters[count] = chat_lower(text[index + at + count]);
			}
			if (count == (short)sizeof(letters) || chat_link_domain(letters, count) != 2)
				dot = (short)NUMBEROF(dots);
		}
		if (dot == (short)NUMBEROF(dots))
		{
			/* (a dot with spaces both sides) */
			if (text[index] != '.' || !length || line[length - 1] != ' ' || text[index + 1] != ' ')
			{
				line[length++] = chat_lower(text[index++]);
				continue;
			}
			at = 1;
		}
		index = (short)(index + at);
		while (length > 0 && line[length - 1] == ' ')
			length--;
		while (text[index] == ' ')
			index++;
		line[length++] = '.';
	}
	line[length] = 0;
	for (index = 0; index < length; index++)
	{
		if (!strncmp(line + index, "://", 3) || (!strncmp(line + index, "www.", 4) &&
			(index == 0 || !chat_alphanumeric(line[index - 1]))))
		{
			return TRUE;
		}
		/* (a name, a dot and a domain, all of its letters, which ends there) */
		if (line[index] == '.' && index > 0 && chat_alphanumeric(line[index - 1]))
		{
			short end;
			short domain;

			for (end = (short)(index + 1); line[end] >= 'a' && line[end] <= 'z'; end++)
				;
			if (end - index - 1 < 2 || chat_alphanumeric(line[end]))
				continue;
			domain = chat_link_domain(line + index + 1, (short)(end - index - 1));
			if (domain == 2 || (domain == 1 && (line[end] == '/' || line[end] == ':' ||
				(line[end] == '.' && line[end + 1] >= 'a' && line[end + 1] <= 'z'))))
			{
				return TRUE;
			}
		}
		/* (four numbers and three dots, and no more: "1.2.3.4.5" is a
		version's) */
		if (line[index] >= '0' && line[index] <= '9' &&
			(index == 0 || (!chat_alphanumeric(line[index - 1]) && line[index - 1] != '.')))
		{
			short at = index;
			short part;

			for (part = 0; part < 4; part++)
			{
				short digits;

				for (digits = 0; line[at] >= '0' && line[at] <= '9'; at++)
					digits++;
				if (!digits || digits > 3 || (part < 3 && line[at++] != '.'))
					break;
			}
			if (part == 4 && !(line[at] == '.' && line[at + 1] >= '0' && line[at + 1] <= '9'))
				return TRUE;
		}
	}
	return FALSE;
}

/* ---------- the lines */

static boolean chat_network_game(
	void)
{
	short connection = game_connection();

	return connection == _game_connection_network_client || connection == _game_connection_network_server;
}

/* whether this player shows the text chat (display.text_chat): hidden, no
line shows and its keys open nothing */
static boolean chat_shown(
	void)
{
	static boolean shown = TRUE;
	static unsigned long read_at = (unsigned long)-1;

	/* (read again when Settings changes it) */
	if (read_at != config_changes())
	{
		read_at = config_changes();
		shown = config_boolean("display.text_chat");
	}
	return shown;
}

/* between a network game's rounds: its lobby (the main menu's scene ticks
behind its menus: game_time_menu_scene), or a map loading; the carnage
report is the round's */
static boolean chat_in_lobby(
	void)
{
	return chat_network_game() && (!game_in_progress() || game_time_menu_scene());
}

/* a round's carnage report, drawn over the whole screen where its views and
their HUDs were (game_engine_force_single_screen) */
static boolean chat_at_carnage_report(
	void)
{
	return chat_network_game() && game_in_progress() && !game_time_menu_scene() && game_engine_force_single_screen();
}

/* either: where no view nor HUD is drawn, and the lines are drawn over the
screen (network_chat_draw_screen) */
static boolean chat_between_rounds(
	void)
{
	return chat_in_lobby() || chat_at_carnage_report();
}

/* the network game this machine is in, the lobby's list of its players: the
host's own, or a client's copy of it; NULL for none */
static struct network_game *chat_lobby_game(
	void)
{
	struct network_game_server *server = global_network_game_server_get();
	struct network_game_client *client = global_network_game_client_get();

	if (server)
		return network_game_server_get_game(server);
	return client ? network_game_client_get_game(client) : NULL;
}

/* a player of that list, by their place in it; NULL for none */
static struct network_player *chat_lobby_player(
	short player_index)
{
	struct network_game *game = chat_lobby_game();

	if (!game || player_index < 0 || player_index >= HALO_PORT_MAXIMUM_NETWORK_PLAYERS ||
		!network_player_is_valid(&game->players[player_index]))
	{
		return NULL;
	}
	return &game->players[player_index];
}

/* ---------- the host's chat settings */

static boolean chat_host(
	void)
{
	return game_connection() == _game_connection_network_server;
}

/* (the host) its chat settings: network.text_chat's */
static byte chat_host_config_flags(
	void)
{
	char const *setting = config_string("network.text_chat");
	byte flags = 0;

	/* (in either case: HALO_NET_TEXT_CHAT=OFF is off) */
	if (setting && !chat_names_equal(setting, "off"))
	{
		flags |= (byte)(FLAG(_chat_config_allowed_bit) | FLAG(_chat_config_utf8_bit));
		if (chat_names_equal(setting, "links"))
			flags |= (byte)FLAG(_chat_config_links_bit);
	}
	return flags;
}

/* the host's flags, or NONE until a client receives them; zero means off */
static short chat_config_flags(
	void)
{
	if (chat_host())
		return chat_host_config_flags();
	return chat_config.known ? chat_config.flags : NONE;
}

/* ... where this machine is: in the lobby, a client's only once the host
has sent them there (a host without the lobby's chat never does) */
static short chat_place_config_flags(
	void)
{
	if (chat_host() || !chat_in_lobby())
		return chat_config_flags();
	return chat_config.lobby_known ? chat_config.flags : NONE;
}

static void chat_send_to_clients(void *message, byte type, word size);

static void chat_send_config(
	long machine_index,
	byte flags,
	short host_machine)
{
	struct
	{
		struct distributed_message_header header;
		struct distributed_chat_config config;
	} message;

	csmemset(&message, 0, sizeof(message));
	message.config.flags = flags;
	if (host_machine != NONE)
	{
		message.config.flags |= (byte)FLAG(_chat_config_host_machine_bit);
		message.config.pad[0] = (byte)host_machine;
	}
	if (machine_index == NONE)
		chat_send_to_clients(&message, _distributed_message_chat_config, (word)sizeof(message));
	else
		distributed_send_to_machine_reliably(machine_index, &message, _distributed_message_chat_config, 1,
			(word)sizeof(message));
}

/* (the lobby) a message of one entry to the host, or (the host) to a client
machine, reliably, over the sender's connection: as the map vote's go
(network_map_vote.c), its header of no round's tick or checkpoint */
static void chat_lobby_send(
	long machine_index,
	void *message,
	byte type,
	word size)
{
	struct distributed_message_header *header = (struct distributed_message_header *)message;

	header->header = 0;
	build_message_header(&header->header, size, 2, 0);
	header->type = type;
	header->count = 1;
	header->game_time = game_in_progress() ? game_time_get() : 0;
	header->checkpoint_epoch = 0;
	if (machine_index == NONE)
		network_distributed_client_send_reliably(message, size);
	else
		network_distributed_server_send_to_machine_reliably(machine_index, message, size);
}

/* (the host, in the lobby) its chat settings to every client machine as
they change and every CHAT_CONFIG_MILLISECONDS, and to a machine as it
comes */
static void chat_host_update_lobby_config(
	void)
{
	long machine_indices[MAXIMUM_CHAT_MACHINES];
	short count = distributed_client_machines(machine_indices, MAXIMUM_CHAT_MACHINES);
	boolean present[MAXIMUM_CHAT_MACHINES];
	byte flags = chat_host_config_flags();
	short host_machine = network_game_client_get_local_machine_index();
	unsigned long now = system_milliseconds();
	boolean everyone = !chat_lobby_config.sent || flags != chat_lobby_config.flags ||
		now - chat_lobby_config.sent_at >= CHAT_CONFIG_MILLISECONDS;
	short index;

	csmemset(present, 0, sizeof(present));
	for (index = 0; index < count; index++)
	{
		long machine_index = machine_indices[index];

		if (machine_index < 0 || machine_index >= MAXIMUM_CHAT_MACHINES)
			continue;
		present[machine_index] = TRUE;
		if (everyone || !chat_lobby_config.told[machine_index])
		{
			struct
			{
				struct distributed_message_header header;
				struct distributed_chat_config config;
			} message;

			csmemset(&message, 0, sizeof(message));
			message.config.flags = flags;
			if (host_machine != NONE)
			{
				message.config.flags |= (byte)FLAG(_chat_config_host_machine_bit);
				message.config.pad[0] = (byte)host_machine;
			}
			chat_lobby_send(machine_index, &message, _distributed_message_lobby_chat_config, (word)sizeof(message));
			chat_lobby_config.told[machine_index] = TRUE;
		}
	}
	for (index = 0; index < MAXIMUM_CHAT_MACHINES; index++)
	{
		if (!present[index])
			chat_lobby_config.told[index] = FALSE;
	}
	if (everyone)
	{
		chat_lobby_config.sent = TRUE;
		chat_lobby_config.flags = flags;
		chat_lobby_config.sent_at = now;
	}
}

/* (a client, in the lobby) the host's chat settings there, over its
connection's stream alone, as a round's (network_chat_handle_config) */
static void chat_lobby_handle_config(
	void const *entries,
	boolean from_stream)
{
	struct distributed_chat_config config;

	if (game_connection() != _game_connection_network_client || !from_stream)
		return;
	csmemcpy(&config, entries, sizeof(config));
	if (!chat_config.lobby_known)
		chat_off_noticed = FALSE;
	chat_config.lobby_known = TRUE;
	chat_config.host_named = TEST_FLAG(config.flags, _chat_config_host_machine_bit) != 0;
	chat_config.host_machine = chat_config.host_named ? (short)config.pad[0] : 0;
	chat_config.flags = (byte)(config.flags & (byte)~(byte)FLAG(_chat_config_host_machine_bit));
}

void network_chat_send_config(
	long machine_index)
{
	chat_send_config(machine_index, chat_host_config_flags(), network_game_client_get_local_machine_index());
}

static void chat_host_update_config(
	void)
{
	byte flags = chat_host_config_flags();
	unsigned long now = system_milliseconds();
	short host_machine = network_game_client_get_local_machine_index();

	if (chat_config.known && flags == chat_config.flags &&
		chat_config.host_named == (host_machine != NONE) &&
		(!chat_config.host_named || chat_config.host_machine == host_machine) &&
		now - chat_config.sent < CHAT_CONFIG_MILLISECONDS)
		return;
	chat_config.known = TRUE;
	chat_config.flags = flags;
	chat_config.host_named = host_machine != NONE;
	chat_config.host_machine = host_machine;
	chat_config.sent = now;
	chat_send_config(NONE, flags, host_machine);
}

void network_chat_handle_config(
	void const *entries,
	boolean from_stream)
{
	struct distributed_chat_config config;

	if (game_connection() != _game_connection_network_client || !from_stream)
		return;
	csmemcpy(&config, entries, sizeof(config));
	if (!chat_config.known)
		chat_off_noticed = FALSE;
	chat_config.known = TRUE;
	chat_config.host_named = TEST_FLAG(config.flags, _chat_config_host_machine_bit) != 0;
	chat_config.host_machine = chat_config.host_named ? (short)config.pad[0] : 0;
	chat_config.flags = (byte)(config.flags & (byte)~(byte)FLAG(_chat_config_host_machine_bit));
}

word network_chat_config_entry_size(
	void)
{
	return sizeof(struct distributed_chat_config);
}

/* why a line cannot be sent; an empty line checks permission to open chat */
static char const *chat_refused(
	short flags,
	char const *text)
{
	if (flags == NONE)
		return "Waiting for host chat settings";
	if (!TEST_FLAG(flags, _chat_config_allowed_bit))
		return "Text chat is off in this game";
	if (!TEST_FLAG(flags, _chat_config_links_bit) && chat_text_has_link(text))
		return "Links aren't allowed in this game";
	return NULL;
}

/* ---------- the server's word filter (server.chat_filter)

A dedicated server may keep words out of its chat and its players' names:
the words of streamer mode's list (text_filter_match.c), by group (slurs,
swearing, insults) and the least severity each keeps out, its own settings'
(server.chat_filter_slurs...). "censor" stars a line's words before the
line goes on; "block" refuses the line (its sender told why) and a machine
whose player's name has them at the door
(network_game_server_accept_client_machine_into_game). Off by default. */

enum
{
	_chat_filter_off,
	_chat_filter_censor,
	_chat_filter_block
};

/* server.chat_filter's mode (in either case; anything else: off) */
static short chat_filter_mode(
	char const *setting)
{
	if (setting && chat_names_equal(setting, "censor"))
		return _chat_filter_censor;
	if (setting && chat_names_equal(setting, "block"))
		return _chat_filter_block;
	return _chat_filter_off;
}

/* a group's level: the least severity kept out ("mild" keeps out every
term of the group; anything else: off) */
static unsigned char chat_filter_level(
	char const *setting)
{
	if (setting && chat_names_equal(setting, "mild"))
		return _text_filter_mild;
	if (setting && chat_names_equal(setting, "strong"))
		return _text_filter_strong;
	if (setting && chat_names_equal(setting, "severe"))
		return _text_filter_severe;
	return _text_filter_off;
}

/* a line's marked characters as stars, in place */
static void chat_filter_star(
	char *text,
	unsigned char const *marked,
	long length)
{
	long read = 0, written = 0, index = 0;

	while (read < length && text[read])
	{
		unsigned long code;
		short size = chat_utf8_character(text + read, length - read, &code);
		long end = read + (size ? size : 1);

		if (marked[index++] && text[read] != ' ')
			text[written++] = '*';
		else
			while (read < end)
				text[written++] = text[read++];
		read = end;
	}
	if (written < length)
		text[written] = 0;
}

/* (the host) the filter's mode, off but on a dedicated server */
static short chat_filter_mode_now(
	void)
{
	return halo_server_mode() ? chat_filter_mode(config_string("server.chat_filter")) : _chat_filter_off;
}

/* which characters of the line are the filter's words, one mark per
decoded character */
static long chat_filter_marks(
	char const *text,
	unsigned char *marked)
{
	unsigned short units[CHAT_TEXT_SIZE];
	unsigned char levels[NUMBER_OF_TEXT_FILTER_GROUPS];
	long length = 0;
	long remaining = csstrlen(text);

	while (remaining && length < CHAT_TEXT_SIZE)
	{
		unsigned long code;
		short size = chat_utf8_character(text, remaining, &code);

		units[length++] = size && code <= 0xFFFF ? (unsigned short)code : 0xFFFD;
		text += size ? size : 1;
		remaining -= size ? size : 1;
	}
	if (!length)
		return 0;
	levels[_text_filter_slurs] = chat_filter_level(config_string("server.chat_filter_slurs"));
	levels[_text_filter_swearing] = chat_filter_level(config_string("server.chat_filter_swearing"));
	levels[_text_filter_insults] = chat_filter_level(config_string("server.chat_filter_insults"));
	levels[_text_filter_own] = _text_filter_off;
	return text_filter_censor(units, length, FALSE, levels, marked);
}

boolean network_chat_name_blocked(
	wchar_t const *name,
	short length)
{
	char text[CHAT_TEXT_SIZE];
	unsigned char marked[CHAT_TEXT_SIZE];
	short index;

	if (chat_filter_mode_now() != _chat_filter_block)
		return FALSE;
	for (index = 0; index < length && index < CHAT_TEXT_SIZE - 1 && name[index]; index++)
		text[index] = name[index] >= ' ' && name[index] <= '~' ? (char)name[index] : ' ';
	text[index] = 0;
	return chat_filter_marks(text, marked) > 0;
}

/* the characters of a player's name a line keeps (at most CHAT_NAME_SIZE - 1) */
static short chat_player_name_length(
	struct player_datum const *player)
{
	short length;

	for (length = 0; length < CHAT_NAME_SIZE - 1 && length < (short)NUMBEROF(player->name) && player->name[length];
		length++)
		;
	return length;
}

/* a player's name in ASCII ("?" for what is not), as debug.txt and /mute
have it */
static void chat_player_name_ascii(
	struct player_datum const *player,
	char *name)
{
	short length = chat_player_name_length(player);
	short index;

	for (index = 0; index < length; index++)
		name[index] = player_name_character_ascii(player->name[index]);
	name[length] = 0;
}

/* A protocol-44 host may or may not announce departures. Keep the HUD quit
message unless the same departure was actually shown in the local chat. */
boolean network_chat_shows_player_leave(
	struct player_datum const *player)
{
	char name[CHAT_NAME_SIZE];
	char notice[CHAT_TEXT_SIZE];
	unsigned long now = system_milliseconds();
	short index;

	if (!chat_network_game() || !chat_shown())
		return FALSE;
	chat_player_name_ascii(player, name);
	snprintf(notice, sizeof(notice), "%s left the game", name);
	for (index = 0; index < chat_line_count; index++)
	{
		struct chat_line const *line = &chat_lines[(chat_newest_line - index + CHAT_MAXIMUM_LINES) % CHAT_MAXIMUM_LINES];

		if (now - line->time >= CHAT_LINE_MILLISECONDS)
			break;
		if (line->color == _chat_color_notice && !csstrcmp(line->text, notice))
			return TRUE;
	}
	return FALSE;
}

/* the newest line, cleared (the oldest gives way) */
static struct chat_line *chat_new_line(
	char const *text)
{
	struct chat_line *line;

	chat_newest_line = (short)((chat_newest_line + 1) % CHAT_MAXIMUM_LINES);
	if (chat_line_count < CHAT_MAXIMUM_LINES)
		chat_line_count++;
	if ((chat_history.messages || chat_history.rows) && chat_history.messages < CHAT_MAXIMUM_LINES)
	{
		chat_history.messages++;
		/* (the new line can wrap and the oldest may have fallen out) */
		chat_history.width = 0;
	}
	line = &chat_lines[chat_newest_line];
	csmemset(line, 0, sizeof(*line));
	csstrncpy(line->text, text, CHAT_TEXT_SIZE - 1);
	line->time = system_milliseconds();
	return line;
}

/* the local players, a bit for each */
static short chat_local_players(
	void)
{
	short players = 0;
	short local_player_index;

	for (local_player_index = local_player_get_next(NONE); local_player_index != NONE;
		local_player_index = local_player_get_next(local_player_index))
	{
		if (local_player_index >= 0 && local_player_index < MAXIMUM_LOCAL_PLAYERS)
			players |= (short)FLAG(local_player_index);
	}
	return players;
}

static short chat_local_hearers(struct player_datum const *sender, short player_index, short channel);

/* the machine running the game: this one, when it is the host; the machine
its settings named; or the first machine, which a host that does not say
still is */
static short chat_host_machine(
	void)
{
	if (chat_host())
		return network_game_client_get_local_machine_index();
	if (chat_config.host_named)
		return chat_config.host_machine;
	return 0;
}

/* a dedicated server can have a visitor in the first slot, so wait for
the host to identify itself before marking a player as host */
short network_chat_lobby_host_machine(void)
{
	short machine;

	if (!chat_host() && (!chat_config.lobby_known || !chat_config.host_named))
		return NONE;
	machine = chat_host_machine();
	return machine >= 0 && machine < MAXIMUM_CHAT_MACHINES ? machine : NONE;
}

/* a person on the machine running the game. a client says so from that
machine, including when the host did not mark the line. a bot's machine is
not this one */
static boolean chat_machine_is_host(
	short machine)
{
	short host_machine = chat_host_machine();

	if (host_machine == NONE || machine != host_machine)
		return FALSE;
	return !bots_machine_is_bot(machine);
}

static boolean chat_player_is_host(
	struct player_datum const *player)
{
	if (!player)
		return FALSE;
	return chat_machine_is_host((short)player->network_player_data.machine_index);
}

/* a line shown, from a player (absolute index). host_name: their name is white */
static void chat_add_line(
	short player_index,
	short channel,
	char const *text,
	boolean host_name)
{
	struct player_datum *player = distributed_player(player_index);
	struct chat_line *line;
	char name[CHAT_NAME_SIZE];

	/* (nor one of a machine this player muted on the scoreboard: its voice
	and its lines, here alone) */
	if (!player || network_voice_machine_muted(player->network_player_data.machine_index))
		return;
	if (!host_name)
		host_name = chat_player_is_host(player);
	line = chat_new_line(text);
	csmemcpy(line->name, player->name, chat_player_name_length(player) * sizeof(line->name[0]));
	line->color = host_name ? _chat_color_host :
		game_engine_has_teams() && player->team_index == 0 ? _chat_color_red : _chat_color_blue;
	line->channel = channel;
	line->hearers = chat_local_hearers(player, player_index, channel);
	/* (the player's name keeps the log's ASCII spelling) */
	chat_player_name_ascii(player, name);
	error(_error_log, "chat%s: %s: %s", channel == _chat_channel_team ? " (team)" :
		channel == _chat_channel_vehicle ? " (vehicle)" : "", name, line->text);
}

/* (the lobby) a player's name in the network game's list: its length (at
most CHAT_NAME_SIZE - 1), and in ASCII, as debug.txt and /mute have it */
static short chat_lobby_name_length(
	struct network_player const *player)
{
	short length;

	for (length = 0; length < CHAT_NAME_SIZE - 1 && length < (short)NUMBEROF(player->name) && player->name[length];
		length++)
		;
	return length;
}

static void chat_lobby_name_ascii(
	struct network_player const *player,
	char *name)
{
	short length = chat_lobby_name_length(player);
	short index;

	for (index = 0; index < length; index++)
		name[index] = player_name_character_ascii(player->name[index]);
	name[length] = 0;
}

/* (the lobby) a line shown, from a player of the network game's list (their
place in it), heard by every local player: there is one screen.
host_name: their name is white */
static void chat_lobby_add_line(
	short player_index,
	short channel,
	char const *text,
	boolean host_name)
{
	struct network_game *game = chat_lobby_game();
	struct network_player *player = chat_lobby_player(player_index);
	struct chat_line *line;
	char name[CHAT_NAME_SIZE];

	/* (nor one of a machine this player muted on the scoreboard) */
	if (!player || network_voice_machine_muted(player->machine_index))
		return;
	if (!host_name)
		host_name = chat_machine_is_host((short)player->machine_index);
	line = chat_new_line(text);
	csmemcpy(line->name, player->name, chat_lobby_name_length(player) * sizeof(line->name[0]));
	line->color = host_name ? _chat_color_host :
		game->variant.universal_variant.teams && player->team_index == 0 ? _chat_color_red : _chat_color_blue;
	line->channel = channel;
	line->hearers = (short)(FLAG(MAXIMUM_LOCAL_PLAYERS) - 1);
	chat_lobby_name_ascii(player, name);
	error(_error_log, "chat%s: %s: %s", channel == _chat_channel_team ? " (team)" : "", name, line->text);
}

/* a notice shown (the host's): its text alone */
static void chat_add_notice(
	char const *text)
{
	struct chat_line *line = chat_new_line(text);

	line->color = _chat_color_notice;
	line->channel = _chat_channel_everyone;
	line->hearers = chat_local_players();
	error(_error_log, "chat notice: %s", line->text);
}

/* ---------- the host */

/* the vehicle a player rides in, the outermost (a vehicle carried by another
is in that one); NONE for none, or no unit */
static long chat_player_vehicle(
	struct player_datum const *player)
{
	long object_index = player->unit_index;
	long vehicle_index = NONE;

	/* (each object riding in its parent: a unit in a seat is its vehicle's child) */
	while (object_index != NONE)
	{
		struct object_datum *object = object_try_and_get(object_index);

		if (!object || object->object.parent_object_index == NONE)
			break;
		vehicle_index = object->object.parent_object_index;
		object_index = vehicle_index;
	}
	return vehicle_index;
}

/* the local players who hear a line from a player (absolute index) to a
channel, a bit for each: its sender, and those chat_hears says; every local
player when none does (the host found this machine hears it, whatever the
players' vehicles were here a moment before) */
static short chat_local_hearers(
	struct player_datum const *sender,
	short player_index,
	short channel)
{
	boolean has_teams = game_engine_has_teams();
	long sender_vehicle = chat_player_vehicle(sender);
	short hearers = 0;
	short local_player_index;

	for (local_player_index = local_player_get_next(NONE); local_player_index != NONE;
		local_player_index = local_player_get_next(local_player_index))
	{
		long local_index = local_player_get_player_index(local_player_index);

		if (local_player_index >= 0 && local_player_index < MAXIMUM_LOCAL_PLAYERS && local_index != NONE &&
			((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(local_index) == player_index ||
				chat_hears(channel, has_teams, sender->team_index, player_get(local_index)->team_index,
					sender_vehicle, chat_player_vehicle(player_get(local_index)))))
		{
			hearers |= (short)FLAG(local_player_index);
		}
	}
	return hearers ? hearers : chat_local_players();
}

/* a line's message: from a player (absolute index; NONE for the host's
notice), its flags and its text */
static void chat_message_new(
	struct chat_message *message,
	short player_index,
	byte flags,
	char const *text)
{
	csmemset(message, 0, sizeof(*message));
	if (player_index != NONE)
		message->line.player_index = distributed_player_to_byte(player_index);
	message->line.flags = flags;
	csstrncpy(message->line.text, text, CHAT_TEXT_SIZE - 1);
}

/* (the host) a message of one entry sent to every client machine, reliably */
static void chat_send_to_clients(
	void *message,
	byte type,
	word size)
{
	long machine_indices[MAXIMUM_CHAT_MACHINES];
	short count = distributed_client_machines(machine_indices, MAXIMUM_CHAT_MACHINES);
	short index;

	for (index = 0; index < count; index++)
		distributed_send_to_machine_reliably(machine_indices[index], message, type, 1, size);
}

/* whether a name claims to be an OP's: "[op]" in it, in either case */
static boolean chat_name_claims_op(
	char const *name)
{
	static char const claim[] = "[op]";
	long index;

	for (index = 0; name[index]; index++)
	{
		long matched = 0;

		while (claim[matched] && chat_lower(name[index + matched]) == claim[matched])
			matched++;
		if (!claim[matched])
			return TRUE;
	}
	return FALSE;
}

/* whether a line claims to be an OP's: "[op]" at its start (after spaces),
in either case */
static boolean chat_text_claims_op(
	char const *text)
{
	static char const claim[] = "[op]";
	long matched = 0;

	while (*text == ' ')
		text++;
	while (claim[matched] && chat_lower(text[matched]) == claim[matched])
		matched++;
	return !claim[matched];
}

/* an OP's line with the tag before it: "[OP] hello", into line of size bytes;
how much of the text it took (a long one, cut at a space if it can be, goes
on in the next) */
static long chat_op_line(
	char *line,
	long size,
	char const *text)
{
	long used = snprintf(line, (size_t)size, "[OP] ");
	long room = size - 1 - used;
	long taken = (long)strlen(text);

	if (taken > room)
	{
		for (taken = room; taken > 0 && text[taken] != ' '; taken--)
		{
		}
		if (taken == 0)
		{
			taken = room;
			while (taken > 0 && ((unsigned char)text[taken] & 0xC0) == 0x80)
				taken--;
		}
	}
	snprintf(line + used, (size_t)(room + 1), "%.*s", (int)taken, text);
	while (text[taken] == ' ')
		taken++;
	return taken;
}

/* The same channel, sender and flags, with text chosen per connection.
Clear unused bytes so a shorter fallback cannot leak the original suffix. */
static void chat_send_line(long machine, struct chat_message *message)
{
	struct chat_message legacy;

	if (!network_game_server_supports(machine, HALO_PORT_JOIN_UTF8))
	{
		legacy = *message;
		csmemset(legacy.line.text, 0, sizeof(legacy.line.text));
		chat_ascii_line(legacy.line.text, message->line.text);
		message = &legacy;
	}
	/* (in the lobby, its own kind: chat_lobby_send) */
	if (chat_in_lobby())
	{
		chat_lobby_send(machine, message, _distributed_message_lobby_chat_down, (word)sizeof(*message));
		return;
	}
	distributed_send_to_machine_reliably(machine, message, _distributed_message_chat_down, 1,
		(word)sizeof(*message));
}

/* (the host, in the lobby) whether a machine hears a line of a player of the
network game's list (their place in it) to a channel: the sender's own
machine, and one with a player who hears it (chat_hears: no one rides a
vehicle in the lobby, so a vehicle's line goes to the sender's alone) */
static boolean chat_lobby_machine_hears(
	struct network_game *game,
	long machine_index,
	short sender_index,
	short channel)
{
	struct network_player const *sender = &game->players[sender_index];
	boolean has_teams = game->variant.universal_variant.teams != 0;
	short index;

	if (sender->machine_index == machine_index)
		return TRUE;
	for (index = 0; index < HALO_PORT_MAXIMUM_NETWORK_PLAYERS; index++)
	{
		struct network_player *player = &game->players[index];

		if (network_player_is_valid(player) && player->machine_index == machine_index &&
			chat_hears(channel, has_teams, sender->team_index, player->team_index, NONE, NONE))
		{
			return TRUE;
		}
	}
	return FALSE;
}

/* (the host, in the lobby) a line of a player of the network game's list
(their place in it), sent on to every machine that hears it (and the
sender's) and shown here if this machine hears it, as a round's
(chat_host_send) */
static void chat_lobby_host_send(
	short player_index,
	short channel,
	char const *text)
{
	struct network_game *game = chat_lobby_game();
	struct network_player *sender = chat_lobby_player(player_index);
	long machine_indices[MAXIMUM_CHAT_MACHINES];
	short count = distributed_client_machines(machine_indices, MAXIMUM_CHAT_MACHINES);
	long local_machine = network_game_client_get_local_machine_index();
	struct chat_message message;
	short index;
	byte flags;
	boolean host_name;
	boolean op;
	char const *rest = text;

	if (!game || !sender)
		return;
	host_name = chat_machine_is_host((short)sender->machine_index);
	flags = chat_channel_flags(channel);
	if (host_name)
		flags |= (byte)FLAG(_chat_line_host_bit);
	server_event_lobby_chat(player_index, channel, text);
	/* (an OP's: their own line still, the tag before its text) */
	op = server_commands_player_is_op(sender->machine_index, sender->controller_index);
	do
	{
		char line[CHAT_TEXT_SIZE];
		char const *said = text;

		if (op)
		{
			rest += chat_op_line(line, sizeof(line), rest);
			said = line;
		}
		chat_message_new(&message, NONE, flags, said);
		message.line.player_index = (byte)player_index;
		for (index = 0; index < count; index++)
		{
			if (chat_lobby_machine_hears(game, machine_indices[index], player_index, channel))
				chat_send_line(machine_indices[index], &message);
		}
		if (local_machine != NONE && chat_lobby_machine_hears(game, local_machine, player_index, channel))
			chat_lobby_add_line(player_index, channel, said, host_name);
	}
	while (op && *rest);
}

/* (the host) a player's line, sent on to every machine that hears it (and
the sender's) and shown here if a player of this machine's hears it or said
it */
static void chat_host_send(
	short player_index,
	short channel,
	char const *text)
{
	struct player_datum *sender = distributed_player(player_index);
	boolean has_teams = game_engine_has_teams();
	long sender_vehicle;
	long machine_indices[MAXIMUM_CHAT_MACHINES];
	short count = distributed_client_machines(machine_indices, MAXIMUM_CHAT_MACHINES);
	struct chat_message message;
	short index;
	short local_player_index;
	byte flags;
	boolean host_name;
	boolean op;
	char const *rest = text;

	if (!sender || sender->quit_out_of_game)
		return;
	sender_vehicle = chat_player_vehicle(sender);
	host_name = chat_player_is_host(sender);
	flags = chat_channel_flags(channel);
	if (host_name)
		flags |= (byte)FLAG(_chat_line_host_bit);
	server_event_chat(player_index, channel, text);
	/* (the player's own: not another's on their machine) */
	op = server_commands_player_is_op(sender->network_player_data.machine_index, sender->network_player_data.controller_index);
	do
	{
		char line[CHAT_TEXT_SIZE];
		char const *said = text;

		/* (an OP's: their own line still, the tag before its text, so that
		it is heard on its channel and muted as anyone's) */
		if (op)
		{
			rest += chat_op_line(line, sizeof(line), rest);
			said = line;
		}
		chat_message_new(&message, player_index, flags, said);
		for (index = 0; index < count; index++)
		{
			struct data_iterator iterator;
			struct player_datum *player;
			boolean hears = distributed_machine_has_player(machine_indices[index], player_index);

			data_iterator_new(&iterator, player_data);
			while (!hears && (player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
			{
				hears = !player->quit_out_of_game &&
					distributed_machine_has_player(machine_indices[index],
						(short)DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index)) &&
					chat_hears(channel, has_teams, sender->team_index, player->team_index, sender_vehicle,
						chat_player_vehicle(player));
			}
			if (hears)
				chat_send_line(machine_indices[index], &message);
		}
		for (local_player_index = local_player_get_next(NONE); local_player_index != NONE;
			local_player_index = local_player_get_next(local_player_index))
		{
			long local_index = local_player_get_player_index(local_player_index);

			if (local_index != NONE &&
				((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(local_index) == player_index ||
					chat_hears(channel, has_teams, sender->team_index, player_get(local_index)->team_index,
						sender_vehicle, chat_player_vehicle(player_get(local_index)))))
			{
				chat_add_line(player_index, channel, said, host_name);
				break;
			}
		}
	}
	while (op && *rest);
}

void network_chat_player_notice(
	char const *text,
	long excluded_machine)
{
	struct chat_message message;
	long machines[MAXIMUM_CHAT_MACHINES];
	short count = distributed_client_machines(machines, MAXIMUM_CHAT_MACHINES);
	short index;

	/* The roster uses the same ASCII names as the HUD quit message. */
	chat_message_new(&message, NONE, (byte)FLAG(_chat_line_notice_bit), text);
	for (index = 0; index < count; index++)
	{
		if (machines[index] != excluded_machine)
			distributed_send_to_machine_reliably(machines[index], &message,
				_distributed_message_chat_down, 1, (word)sizeof(message));
	}
	if (excluded_machine == NONE || excluded_machine != network_game_client_get_local_machine_index())
		chat_add_notice(text);
}

/* (the host) a notice to a client machine; or (NONE) to every one, and
shown here */
static void chat_host_notice(
	long machine_index,
	char const *text)
{
	struct chat_message message;

	chat_message_new(&message, NONE, (byte)FLAG(_chat_line_notice_bit), text);
	if (machine_index != NONE)
	{
		chat_send_line(machine_index, &message);
		return;
	}
	{
		long machines[MAXIMUM_CHAT_MACHINES];
		short count = distributed_client_machines(machines, MAXIMUM_CHAT_MACHINES);
		short index;

		for (index = 0; index < count; index++)
			chat_send_line(machines[index], &message);
	}
	chat_add_notice(text);
}

/* the lines "!help" answers with, a notice's length each: the chat's
commands the player can use in this game, by the host's settings (an OP's
to an OP alone, and "!op" to no one: the admin tells an OP their code); the
count */
static short chat_help_lines(
	char const *lines[CHAT_HELP_LINES],
	boolean op,
	boolean host_player)
{
	short count = 0;

	if (config_boolean("network.vote_end_game"))
		lines[count++] = "!endgame: start a vote to end the game";
	if (config_boolean("network.votekick") || config_boolean("network.vote_end_game"))
		lines[count++] = "!yes or !no: vote in the vote running";
	if (halo_server_mode() && config_boolean("server.team_switch"))
		lines[count++] = "!switch or !team: move to the other team";
	/* (the host's own players' alone: only the host mutes) */
	if (host_player)
		lines[count++] = "/mute <player> [minutes], /unmute <player>";
	if (halo_server_mode() && op)
	{
		lines[count++] = "OP: !kick <player>, !ban <player> 30m|2h|1d [reason]";
		lines[count++] = "OP: !mute <player> [minutes], !unmute <player>";
		lines[count++] = "OP: !next (the next game), !map <map> [gametype]";
	}
	if (!count)
		lines[count++] = "There are no chat commands in this game";
	return count;
}

/* (the host) "!help" answered to the machine that said it alone; NONE: the
host's own player */
static void chat_host_help(
	long machine_index,
	boolean op)
{
	char const *lines[CHAT_HELP_LINES];
	short count = chat_help_lines(lines, op, machine_index == NONE);
	short index;

	for (index = 0; index < count; index++)
	{
		if (machine_index == NONE)
			chat_add_notice(lines[index]);
		else
			chat_host_notice(machine_index, lines[index]);
	}
}

/* (the host) a player's name muted for everyone, their lines and their
voice (network_voice.c), for minutes, every machine told; FALSE (said to the
host alone) when every mute is held */
static boolean chat_host_mute_name(
	char const *name,
	short minutes)
{
	char notice[2 * CHAT_TEXT_SIZE];

	if (!chat_mute_set(chat_mutes, NUMBEROF(chat_mutes), name, minutes, system_milliseconds()))
	{
		chat_add_notice("Too many players are muted");
		return FALSE;
	}
	snprintf(notice, sizeof(notice), "%s muted for %d minute%s", name, minutes, chat_minutes_plural(minutes));
	chat_host_notice(NONE, notice);
	return TRUE;
}

/* (the host) a player's name unmuted, every machine told; FALSE (said to
the host alone) when it was not muted */
static boolean chat_host_unmute_name(
	char const *name)
{
	struct chat_mute *mute = chat_mute_find(chat_mutes, NUMBEROF(chat_mutes), name, system_milliseconds());
	char notice[2 * CHAT_TEXT_SIZE];

	if (!mute)
	{
		snprintf(notice, sizeof(notice), "%s isn't muted", name);
		chat_add_notice(notice);
		return FALSE;
	}
	mute->active = FALSE;
	snprintf(notice, sizeof(notice), "%s unmuted", name);
	chat_host_notice(NONE, notice);
	return TRUE;
}

/* (the host) its player's /mute or /unmute: the player named muted for the
minutes, or let speak again, every machine told; what is wrong with it shown
to the host alone; FALSE for a line that is no command (said as it is) */
static boolean chat_host_command(
	short speaker_index,
	char const *text)
{
	char typed[CHAT_TEXT_SIZE];
	char names[MAXIMUM_TRACKED_PLAYERS][CHAT_NAME_SIZE];
	char notice[2 * CHAT_TEXT_SIZE];
	struct data_iterator iterator;
	struct player_datum *player;
	short minutes;
	short command = chat_command_parse(text, typed, sizeof(typed), &minutes);
	short found;
	short place;

	if (command == _chat_command_none)
		return FALSE;
	if (command == _chat_command_usage)
	{
		chat_add_notice("Say /mute <player> [minutes] or /unmute <player>");
		return TRUE;
	}
	csmemset(names, 0, sizeof(names));
	/* (in the lobby, the network game's list's, by place in it, as the
	speaker is) */
	for (place = 0; chat_in_lobby() && place < MAXIMUM_TRACKED_PLAYERS && place < HALO_PORT_MAXIMUM_NETWORK_PLAYERS;
		place++)
	{
		if (chat_lobby_player(place))
			chat_lobby_name_ascii(chat_lobby_player(place), names[place]);
	}
	data_iterator_new(&iterator, player_data);
	while (!chat_in_lobby() && (player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index);

		if (!player->quit_out_of_game && index >= 0 && index < MAXIMUM_TRACKED_PLAYERS)
			chat_player_name_ascii(player, names[index]);
	}
	found = chat_name_match(typed, (char const (*)[CHAT_NAME_SIZE])names, MAXIMUM_TRACKED_PLAYERS);
	if (found == NONE)
		snprintf(notice, sizeof(notice), "No player's name begins with \"%s\"", typed);
	else if (found == CHAT_NAME_AMBIGUOUS)
		snprintf(notice, sizeof(notice), "More than one player's name begins with \"%s\"", typed);
	else if (found == speaker_index)
		snprintf(notice, sizeof(notice), "You can't %s yourself", command == _chat_command_mute ? "mute" : "unmute");
	else if (command == _chat_command_mute)
	{
		chat_host_mute_name(names[found], minutes);
		return TRUE;
	}
	else
	{
		chat_host_unmute_name(names[found]);
		return TRUE;
	}
	chat_add_notice(notice);
	return TRUE;
}

short network_chat_host_mute_minutes(
	short player_index)
{
	struct player_datum *player = chat_host() ? distributed_player(player_index) : NULL;
	unsigned long now = system_milliseconds();
	struct chat_mute *mute;
	char name[CHAT_NAME_SIZE];

	if (!player)
		return 0;
	chat_player_name_ascii(player, name);
	mute = chat_mute_find(chat_mutes, NUMBEROF(chat_mutes), name, now);
	return mute ? chat_mute_minutes_left(mute, now) : 0;
}

void network_chat_host_mute(
	short player_index,
	boolean mute)
{
	struct player_datum *player = chat_host() ? distributed_player(player_index) : NULL;
	char name[CHAT_NAME_SIZE];

	if (!player)
		return;
	chat_player_name_ascii(player, name);
	if (mute)
		chat_host_mute_name(name, CHAT_MUTE_DEFAULT_MINUTES);
	else
		chat_host_unmute_name(name);
}

boolean network_chat_host_mute_named(
	char const *name,
	short minutes,
	boolean mute)
{
	if (!chat_host() || !name || !name[0])
		return FALSE;
	if (!mute)
		return chat_host_unmute_name(name);
	return chat_host_mute_name(name, minutes > 0 ? minutes : CHAT_MUTE_DEFAULT_MINUTES);
}

boolean network_chat_host_name_muted(
	wchar_t const *name)
{
	char ascii[CHAT_NAME_SIZE];
	short index;

	/* (the network game's names, the lobby's too: none muted but the host's) */
	for (index = 0; index < CHAT_NAME_SIZE - 1 && name[index]; index++)
		ascii[index] = player_name_character_ascii(name[index]);
	ascii[index] = 0;
	return index && chat_mute_find(chat_mutes, NUMBEROF(chat_mutes), ascii, system_milliseconds()) != NULL;
}

void network_chat_handle_up(
	long machine_index,
	void const *entries,
	boolean from_stream)
{
	struct distributed_chat_line line;
	char text[CHAT_TEXT_SIZE];
	char name[CHAT_NAME_SIZE];
	struct player_datum *sender;
	struct chat_mute *mute;
	char const *refused;
	unsigned long now = system_milliseconds();

	if (!chat_host() || machine_index < 0 || machine_index >= MAXIMUM_CHAT_MACHINES || !from_stream)
		return;
	csmemcpy(&line, entries, sizeof(line));
	/* (one of the machine's own players; then counted, and its text) */
	if (line.player_index >= MAXIMUM_TRACKED_PLAYERS ||
		!distributed_machine_has_player(machine_index, line.player_index) ||
		!chat_rate_take(&chat_rates[machine_index], now) ||
		!chat_text_clean(text, line.text, CHAT_TEXT_SIZE) ||
		(sender = distributed_player(line.player_index)) == NULL || sender->quit_out_of_game)
	{
		return;
	}
	/* (a muted player's line goes no further: they are told for how long) */
	chat_player_name_ascii(sender, name);
	/* (a dedicated server's "!op <code>": said to no one, the code in it) */
	if (server_commands_op_login(machine_index, sender->network_player_data.controller_index, name, text))
		return;
	/* (an OP's command: not said, muted or not) */
	if (server_commands_op_chat(machine_index, sender->network_player_data.controller_index, name, text))
		return;
	/* (a player's "!help": muted or not, answered to them alone) */
	if (chat_command_word(text, "!help"))
	{
		chat_host_help(machine_index,
			server_commands_player_is_op(machine_index, sender->network_player_data.controller_index));
		return;
	}
	/* (nor a name or a line made up to look like an OP's) */
	if (halo_server_mode() && !server_commands_player_is_op(machine_index, sender->network_player_data.controller_index))
	{
		if (chat_name_claims_op(name))
		{
			chat_host_notice(machine_index, "Your line was not sent: \"[OP]\" in a name is for this server's OPs");
			return;
		}
		if (chat_text_claims_op(text))
		{
			chat_host_notice(machine_index, "Your line was not sent: \"[OP]\" is for this server's OPs");
			return;
		}
	}
	/* (a dedicated server's player's "!switch" or "!team", the whole line,
	muted or not: said to no one, they are moved to the other team and
	everyone told, or told why not: server_team_switch.c) */
	if (halo_server_mode() && chat_team_switch_command(text))
	{
		char notice[CHAT_TEXT_SIZE];

		if (server_team_switch(DATUM_INDEX_NEW(line.player_index, sender->identifier), name, notice,
				(long)sizeof(notice)))
		{
			chat_host_notice(NONE, notice);
		}
		else
		{
			chat_host_notice(machine_index, notice);
		}
		return;
	}
	if ((mute = chat_mute_find(chat_mutes, NUMBEROF(chat_mutes), name, now)) != NULL)
	{
		short minutes = chat_mute_minutes_left(mute, now);
		char notice[CHAT_TEXT_SIZE];

		snprintf(notice, sizeof(notice), "You are muted for %d more minute%s", minutes, chat_minutes_plural(minutes));
		chat_host_notice(machine_index, notice);
		return;
	}
	/* (nor one the host's settings refuse, whatever the client knew of them:
	the sender is told why) */
	if ((refused = chat_refused(chat_host_config_flags(), text)) != NULL)
	{
		chat_host_notice(machine_index, refused);
		return;
	}
	/* (nor, on a dedicated server, one with words its filter keeps out:
	refused, or its words starred) */
	{
		short mode = chat_filter_mode_now();
		unsigned char marked[CHAT_TEXT_SIZE];

		if (mode != _chat_filter_off && chat_filter_marks(text, marked) > 0)
		{
			if (mode == _chat_filter_block)
			{
				platform_log("chat filter: a line of %s not sent (blocked words)", name);
				chat_host_notice(machine_index, "Your line was not sent: it has words this server does not allow");
				return;
			}
			chat_filter_star(text, marked, CHAT_TEXT_SIZE);
			platform_log("chat filter: a line of %s sent with its blocked words starred", name);
		}
	}
	chat_host_send(line.player_index, chat_channel_from_flags(line.flags), text);
}

word network_chat_line_entry_size(
	void)
{
	return sizeof(struct distributed_chat_line);
}

/* ---------- a client */

void network_chat_handle_down(
	void const *entries,
	boolean from_stream)
{
	struct distributed_chat_line line;
	char text[CHAT_TEXT_SIZE];

	if (game_connection() != _game_connection_network_client || !from_stream)
		return;
	csmemcpy(&line, entries, sizeof(line));
	if (!chat_text_clean(text, line.text, CHAT_TEXT_SIZE))
		return;
	if (TEST_FLAG(line.flags, _chat_line_notice_bit))
	{
		chat_add_notice(text);
		return;
	}
	if (distributed_player_from_byte(line.player_index) == NONE)
		return;
	chat_add_line(line.player_index, chat_channel_from_flags(line.flags), text,
		TEST_FLAG(line.flags, _chat_line_host_bit));
}

/* ---------- the lobby's lines */

/* (the host) a client's line in the lobby, from one of that machine's
players in the network game's list, taken as a round's is
(network_chat_handle_up): counted, its text checked, an OP's sign-in and
commands, a made-up "[OP]", a mute, the host's settings and the server's
word filter; "!switch" waits for the round */
static void chat_lobby_handle_up(
	long machine_index,
	void const *entries,
	boolean from_stream)
{
	struct distributed_chat_line line;
	char text[CHAT_TEXT_SIZE];
	char name[CHAT_NAME_SIZE];
	struct network_player *sender;
	struct chat_mute *mute;
	char const *refused;
	unsigned long now = system_milliseconds();

	if (!chat_host() || machine_index < 0 || machine_index >= MAXIMUM_CHAT_MACHINES || !from_stream)
		return;
	csmemcpy(&line, entries, sizeof(line));
	if ((sender = chat_lobby_player(line.player_index)) == NULL || sender->machine_index != machine_index ||
		!chat_rate_take(&chat_rates[machine_index], now) || !chat_text_clean(text, line.text, CHAT_TEXT_SIZE))
	{
		return;
	}
	chat_lobby_name_ascii(sender, name);
	if (server_commands_op_login(machine_index, sender->controller_index, name, text))
		return;
	if (server_commands_op_chat(machine_index, sender->controller_index, name, text))
		return;
	if (chat_command_word(text, "!help"))
	{
		chat_host_help(machine_index, server_commands_player_is_op(machine_index, sender->controller_index));
		return;
	}
	if (halo_server_mode() && !server_commands_player_is_op(machine_index, sender->controller_index))
	{
		if (chat_name_claims_op(name))
		{
			chat_host_notice(machine_index, "Your line was not sent: \"[OP]\" in a name is for this server's OPs");
			return;
		}
		if (chat_text_claims_op(text))
		{
			chat_host_notice(machine_index, "Your line was not sent: \"[OP]\" is for this server's OPs");
			return;
		}
	}
	/* (the teams are changed in a round: server_team_switch.c) */
	if (halo_server_mode() && chat_team_switch_command(text))
	{
		chat_host_notice(machine_index, "Say !switch once the game has started");
		return;
	}
	if ((mute = chat_mute_find(chat_mutes, NUMBEROF(chat_mutes), name, now)) != NULL)
	{
		short minutes = chat_mute_minutes_left(mute, now);
		char notice[CHAT_TEXT_SIZE];

		snprintf(notice, sizeof(notice), "You are muted for %d more minute%s", minutes, chat_minutes_plural(minutes));
		chat_host_notice(machine_index, notice);
		return;
	}
	if ((refused = chat_refused(chat_host_config_flags(), text)) != NULL)
	{
		chat_host_notice(machine_index, refused);
		return;
	}
	{
		short mode = chat_filter_mode_now();
		unsigned char marked[CHAT_TEXT_SIZE];

		if (mode != _chat_filter_off && chat_filter_marks(text, marked) > 0)
		{
			if (mode == _chat_filter_block)
			{
				platform_log("chat filter: a line of %s not sent (blocked words)", name);
				chat_host_notice(machine_index, "Your line was not sent: it has words this server does not allow");
				return;
			}
			chat_filter_star(text, marked, CHAT_TEXT_SIZE);
			platform_log("chat filter: a line of %s sent with its blocked words starred", name);
		}
	}
	chat_lobby_host_send(line.player_index, chat_channel_from_flags(line.flags), text);
}

/* (a client) the host's line in the lobby, over its connection's stream
alone */
static void chat_lobby_handle_down(
	void const *entries,
	boolean from_stream)
{
	struct distributed_chat_line line;
	char text[CHAT_TEXT_SIZE];

	if (game_connection() != _game_connection_network_client || !from_stream)
		return;
	csmemcpy(&line, entries, sizeof(line));
	if (!chat_text_clean(text, line.text, CHAT_TEXT_SIZE))
		return;
	if (TEST_FLAG(line.flags, _chat_line_notice_bit))
	{
		chat_add_notice(text);
		return;
	}
	chat_lobby_add_line(line.player_index, chat_channel_from_flags(line.flags), text,
		TEST_FLAG(line.flags, _chat_line_host_bit));
}

/* The server admits only these lines between rounds. The usual handlers
still check the sender and the contents of the line. */
boolean network_chat_is_client_line(
	word const *message,
	word size,
	boolean lobby)
{
	struct distributed_message_header header;

	if (size != sizeof(struct chat_message))
		return FALSE;
	csmemcpy(&header, message, sizeof(header));
	return header.count == 1 && header.type == (lobby ? _distributed_message_lobby_chat_up : _distributed_message_chat_up);
}

boolean network_chat_handles_lobby_message(
	word const *message,
	word size)
{
	struct distributed_message_header header;

	if (size < sizeof(header))
		return FALSE;
	csmemcpy(&header, message, sizeof(header));
	return header.type == _distributed_message_lobby_chat_up || header.type == _distributed_message_lobby_chat_down ||
		header.type == _distributed_message_lobby_chat_config;
}

void network_chat_handle_lobby_message(
	long machine_index,
	word const *message,
	word size,
	boolean from_stream)
{
	struct distributed_message_header header;
	void const *entries = (byte const *)message + sizeof(header);
	long length = (long)size - (long)sizeof(header);

	if (!network_chat_handles_lobby_message(message, size))
		return;
	csmemcpy(&header, message, sizeof(header));
	/* (in the lobby alone, one entry of its kind's size, a client's up to the
	host and the host's down to a client) */
	if (!chat_in_lobby() || header.count != 1)
		return;
	switch (header.type)
	{
	case _distributed_message_lobby_chat_up:
		if (machine_index != NONE && length == (long)sizeof(struct distributed_chat_line))
			chat_lobby_handle_up(machine_index, entries, from_stream);
		break;
	case _distributed_message_lobby_chat_down:
		if (machine_index == NONE && length == (long)sizeof(struct distributed_chat_line))
			chat_lobby_handle_down(entries, from_stream);
		break;
	case _distributed_message_lobby_chat_config:
		if (machine_index == NONE && length == (long)sizeof(struct distributed_chat_config))
			chat_lobby_handle_config(entries, from_stream);
		break;
	default:
		break;
	}
}

/* ---------- typing */

/* (the lobby) this machine's first player in the network game's list
(their place in it), who types its lines there; NONE for none */
static short chat_lobby_speaker(
	void)
{
	struct network_game *game = chat_lobby_game();
	long machine_index = network_game_client_get_local_machine_index();
	short speaker = NONE;
	short index;

	for (index = 0; game && machine_index != NONE && index < HALO_PORT_MAXIMUM_NETWORK_PLAYERS; index++)
	{
		struct network_player *player = &game->players[index];

		if (network_player_is_valid(player) && player->machine_index == machine_index &&
			(speaker == NONE || player->controller_index < game->players[speaker].controller_index))
		{
			speaker = index;
		}
	}
	return speaker;
}

/* The editor's owner, or the first local player for direct commands; NONE.
In the lobby, its player of the network game's list (their place in it). */
static short chat_speaker(
	boolean typed)
{
	short local_player_index;
	long player_index;

	if (chat_in_lobby())
	{
		short speaker = chat_lobby_speaker();

		return typed && chat_input.active && speaker != chat_input.player ? NONE : speaker;
	}
	local_player_index = typed && chat_input.active ? controller_remap_local_player(chat_input.controller) : local_player_get_next(NONE);
	player_index = local_player_index != NONE ? local_player_get_player_index(local_player_index) : NONE;
	/* A departing player's unfinished line must never become somebody else's. */
	if (typed && chat_input.active && player_index != chat_input.player) return NONE;

	return player_index != NONE ? (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) : NONE;
}

/* the channels a line turns through (Tab, D-pad Up and Down): everyone, the
team and the vehicle; between rounds, where no one rides one, everyone and
the team */
static short chat_channels(
	void)
{
	return chat_between_rounds() ? (short)_chat_channel_vehicle : (short)NUMBER_OF_CHAT_CHANNELS;
}

/* a line said; checked: refused here as the host would refuse it (a test's
client sends one unchecked, as a changed build could, for the host to refuse) */
static void chat_send(
	short channel,
	char const *typed,
	boolean checked,
	boolean from_editor)
{
	char text[CHAT_TEXT_SIZE];
	char name[CHAT_TEXT_SIZE];
	short minutes;
	short player_index = chat_speaker(from_editor);
	boolean lobby = chat_in_lobby();
	char const *refused;

	if (player_index == NONE || !chat_text_clean(text, typed, CHAT_TEXT_SIZE))
		return;
	/* (the votes' words, not said: "!endgame" starts a vote to end the game,
	"!yes" and "!no" vote in the one running, as F1 and F2 do; the host's
	notices tell everyone: network_votekick.c. There is none in the lobby) */
	if (lobby && (chat_command_word(text, "!endgame") || chat_command_word(text, "!yes") ||
		chat_command_word(text, "!no")))
	{
		chat_add_notice("Votes run during a game");
		return;
	}
	if (chat_command_word(text, "!endgame"))
	{
		network_vote_end_game();
		return;
	}
	if (chat_command_word(text, "!yes") || chat_command_word(text, "!no"))
	{
		refused = network_vote_choose(chat_command_word(text, "!yes") != NULL);
		if (refused)
			chat_add_notice(refused);
		return;
	}
	/* (the host's own "!help", answered here; a client's goes to the host) */
	if (chat_host() && chat_command_word(text, "!help"))
	{
		chat_host_help(NONE, FALSE);
		return;
	}
	/* (the host's commands, whatever its settings; a client's is not sent) */
	if (chat_host() && chat_host_command(player_index, text))
		return;
	if (!chat_host() && chat_command_parse(text, name, sizeof(name), &minutes) != _chat_command_none)
	{
		chat_add_notice("Only the host can mute players");
		return;
	}
	/* (a line the host's settings refuse, refused here: the host would) */
	if ((checked || chat_host()) && (refused = chat_refused(chat_place_config_flags(), text)) != NULL)
	{
		chat_add_notice(refused);
		return;
	}
	if (chat_host())
	{
		if (lobby)
			chat_lobby_host_send(player_index, channel, text);
		else
			chat_host_send(player_index, channel, text);
	}
	else
	{
		struct chat_message message;

		char ascii[CHAT_TEXT_SIZE];
		short flags = chat_place_config_flags();
		char const *outgoing = text;

		if ((flags == NONE || !TEST_FLAG(flags, _chat_config_utf8_bit)) && chat_ascii_line(ascii, text))
		{
			if (text[0] == '!')
			{
				chat_add_notice("This host only accepts ASCII commands");
				return;
			}
			chat_add_notice("This host only supports ASCII chat");
			if (!ascii[0])
				return;
			outgoing = ascii;
		}
		/* (in the lobby, the speaker's place in the network game's list, in
		the lobby's kind) */
		if (lobby)
		{
			chat_message_new(&message, NONE, chat_channel_flags(channel), outgoing);
			message.line.player_index = (byte)player_index;
			chat_lobby_send(NONE, &message, _distributed_message_lobby_chat_up, (word)sizeof(message));
			return;
		}
		chat_message_new(&message, player_index, chat_channel_flags(channel), outgoing);
		distributed_send(&message, _distributed_message_chat_up, 1, (word)sizeof(message),
			_distributed_to_host_reliably);
	}
}

void network_chat_host_notice(
	char const *text)
{
	long length = (long)csstrlen(text);
	long start = 0;

	/* (with the chat not shown, the console's red line, whatever
	game.console_log says: the host's notices are for the players) */
	if (!chat_network_game() || !chat_shown())
	{
		terminal_printf(global_real_argb_red, "%s", text);
		return;
	}
	/* (a line of the chat's at most: a longer notice in several, broken at
	a space where there is one) */
	while (start < length)
	{
		char part[CHAT_TEXT_SIZE];
		long end = start + CHAT_TEXT_SIZE - 1;

		if (end >= length)
			end = length;
		else
		{
			long space;

			while (end > start && ((unsigned char)text[end] & 0xC0) == 0x80)
				end--;
			if (end == start)
				end = start + CHAT_TEXT_SIZE - 1;
			for (space = end; space > start && text[space] != ' '; space--)
				;
			if (space > start)
				end = space;
		}
		csmemcpy(part, text + start, end - start);
		part[end - start] = 0;
		chat_add_notice(part);
		for (start = end; start < length && text[start] == ' '; start++)
			;
	}
}

void network_chat_say(
	short channel,
	char const *text)
{
	/* (in a round, or between rounds: chat_in_lobby) */
	if (chat_network_game() && channel >= 0 && channel < NUMBER_OF_CHAT_CHANNELS)
		chat_send(channel, text, TRUE, FALSE);
}

void network_chat_say_unchecked(
	short channel,
	char const *text)
{
	/* (in a round, or between rounds: chat_in_lobby) */
	if (chat_network_game() && channel >= 0 && channel < NUMBER_OF_CHAT_CHANNELS)
		chat_send(channel, text, FALSE, FALSE);
}

void network_chat_host_say(
	char const *text)
{
	if (game_connection() == _game_connection_network_server)
		chat_host_notice(NONE, text);
}

void network_chat_host_say_to_player(
	long player_index,
	char const *text)
{
	long machine_index;

	if (game_connection() != _game_connection_network_server || player_index == NONE)
		return;
	machine_index = distributed_player_machine((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index));
	if (machine_index != NONE)
		chat_host_notice(machine_index, text);
	/* (the host's own player: a bot is none of its local players) */
	else if (player_get(player_index)->local_player_index != NONE)
		chat_add_notice(text);
}

static void chat_input_begin(
	short channel, short controller, boolean physical)
{
	struct key_stroke key;
	short local = controller < 0 ? local_player_get_next(NONE) : controller_remap_local_player(controller);
	long player = local != NONE ? local_player_get_player_index(local) : NONE;
	short local_player_index = 0;

	/* (in the lobby, this machine's player of the network game's list, by
	place in it, as the first local player: chat_speaker) */
	if (chat_in_lobby())
		player = chat_lobby_speaker();
	else if (player != NONE)
		local_player_index = player_get(player)->local_player_index;
	if (player == NONE) return;

	csmemset(&chat_input, 0, sizeof(chat_input));
	chat_input.active = TRUE;
	chat_input.channel = channel;
	chat_scroll = 0;
	chat_input.controller = local_player_index;
	chat_input.player = player;
	chat_input.physical = physical;
	/* (the keys pressed before) */
	while (input_get_key(&key))
		;
}

static void chat_input_end(
	void)
{
#ifdef HALO_WINDOWS
	platform_chat_ime_set(FALSE);
#endif
	if (chat_input.system_keyboard)
		halo_chat_system_keyboard(FALSE);
	chat_input.system_keyboard = FALSE;
	chat_input.active = FALSE;
	chat_keyboard.open = FALSE;
	chat_keyboard.opening_buttons = 0;
	chat_keyboard.drawn = FALSE;
	chat_scroll = 0;
}

/* the line's last character gone */
static void chat_input_delete(
	void)
{
	short length = (short)csstrlen(chat_input.text);

	if (!length)
		return;
	while (--length > 0 && ((unsigned char)chat_input.text[length] & 0xC0) == 0x80)
		;
	chat_input.text[length] = 0;
}

static void chat_input_paste(void)
{
	char clipboard[CHAT_TEXT_SIZE];

	if (platform_clipboard_get(clipboard, sizeof(clipboard)))
		chat_text_append(chat_input.text, clipboard);
}

#ifdef HALO_WINDOWS
static void chat_ime_update(void)
{
	enum halo_chat_ime_action action;
	char text[CHAT_TEXT_SIZE];

	while (chat_input.active && platform_chat_ime_next(&action, text, sizeof(text)))
	{
		switch (action)
		{
		case _chat_ime_text: chat_text_append(chat_input.text, text); break;
		case _chat_ime_submit:
			chat_send(chat_input.channel, chat_input.text, TRUE, TRUE);
			chat_input_end();
			break;
		case _chat_ime_cancel: chat_input_end(); break;
		case _chat_ime_channel:
			chat_input.channel = (short)((chat_input.channel + 1) % chat_channels());
			break;
		case _chat_ime_delete: chat_input_delete(); break;
		case _chat_ime_older: chat_scroll = (short)(chat_scroll + CHAT_PAGE_LINES); break;
		case _chat_ime_newer: chat_scroll = (short)(chat_scroll - CHAT_PAGE_LINES); break;
		case _chat_ime_paste: chat_input_paste(); break;
		}
	}
}
#endif

/* the on-screen keyboard's key picked pressed: its character typed; or
capitals, the page, a space, a delete, or the line sent */
static void chat_keyboard_press(
	void)
{
	if (chat_keyboard.row < CHAT_KEYBOARD_ROWS - 1)
	{
		char typed[2];

		typed[0] = chat_keyboard_character(chat_keyboard.symbols ? chat_keyboard_symbols : chat_keyboard_letters,
			chat_keyboard.row, chat_keyboard.column, chat_keyboard.shift);
		typed[1] = 0;
		chat_text_append(chat_input.text, typed);
		return;
	}
	switch (chat_keyboard.column / CHAT_KEYBOARD_WIDE_COLUMNS)
	{
	case _chat_key_shift:
		chat_keyboard.shift = !chat_keyboard.shift;
		break;
	case _chat_key_symbols:
		chat_keyboard.symbols = !chat_keyboard.symbols;
		break;
	case _chat_key_space:
		chat_text_append(chat_input.text, " ");
		break;
	case _chat_key_delete:
		chat_input_delete();
		break;
	default:
		chat_send(chat_input.channel, chat_input.text, TRUE, TRUE);
		chat_input_end();
		break;
	}
}

/* the on-screen keyboard's controller (pressed: the buttons pressed this
frame, held: those held) and taps: B closes it, Start sends the line, D-pad
Up and Down turn it to everyone, the team or the vehicle, the stick (and
D-pad Left and Right) moves the key picked, A presses it, X deletes, Y
gives capitals; a tap presses the key under it */
static void chat_keyboard_update(
	unsigned long pressed,
	unsigned long held)
{
	unsigned long now = system_milliseconds();
	short rows_down = 0;
	short columns_right = 0;
	float x;
	float y;

	if (TEST_FLAG(pressed, HALO_CHAT_PAD_B))
	{
		chat_input_end();
		return;
	}
	if (TEST_FLAG(pressed, HALO_CHAT_PAD_START))
	{
		chat_send(chat_input.channel, chat_input.text, TRUE, TRUE);
		chat_input_end();
		return;
	}
	if (TEST_FLAG(pressed, HALO_CHAT_PAD_UP))
		chat_input.channel = (short)((chat_input.channel + chat_channels() - 1) % chat_channels());
	if (TEST_FLAG(pressed, HALO_CHAT_PAD_DOWN))
		chat_input.channel = (short)((chat_input.channel + 1) % chat_channels());
	/* (a direction pressed moves the key at once, held, again after a while
	and then quickly) */
	if (TEST_FLAG(held, HALO_CHAT_PAD_STICK_UP))
		rows_down = -1;
	else if (TEST_FLAG(held, HALO_CHAT_PAD_STICK_DOWN))
		rows_down = 1;
	if (TEST_FLAG(held, HALO_CHAT_PAD_STICK_LEFT) || TEST_FLAG(held, HALO_CHAT_PAD_LEFT))
		columns_right = -1;
	else if (TEST_FLAG(held, HALO_CHAT_PAD_STICK_RIGHT) || TEST_FLAG(held, HALO_CHAT_PAD_RIGHT))
		columns_right = 1;
	if (!rows_down && !columns_right)
	{
		chat_keyboard.repeat_at = 0;
	}
	else if (!chat_keyboard.repeat_at || (long)(now - chat_keyboard.repeat_at) >= 0)
	{
		chat_keyboard_move(&chat_keyboard.row, &chat_keyboard.column, rows_down, columns_right);
		chat_keyboard.repeat_at = now + (chat_keyboard.repeat_at ? CHAT_KEYBOARD_REPEAT_MILLISECONDS :
			CHAT_KEYBOARD_REPEAT_FIRST_MILLISECONDS);
	}
	if (TEST_FLAG(pressed, HALO_CHAT_PAD_A))
		chat_keyboard_press();
	if (chat_input.active && TEST_FLAG(pressed, HALO_CHAT_PAD_X))
		chat_input_delete();
	if (chat_input.active && TEST_FLAG(pressed, HALO_CHAT_PAD_Y))
		chat_keyboard.shift = !chat_keyboard.shift;
	/* (a tap on a key presses it; elsewhere it closes the keyboard, as the
	touch controls, B among them, hide while it is up: touch_input.c) */
	if (chat_input.active && chat_input.controller == 0 && halo_chat_taps(&x, &y) && chat_keyboard.drawn)
	{
		if (chat_keyboard_key_at((real)(x * 1000.0f - chat_keyboard.left) / (real)(chat_keyboard.right - chat_keyboard.left),
			(real)(y * 1000.0f - chat_keyboard.top) / (real)(chat_keyboard.bottom - chat_keyboard.top),
			&chat_keyboard.row, &chat_keyboard.column))
		{
			chat_keyboard_press();
		}
		else
			chat_input_end();
	}
}

/* a line begun with D-pad Up, a controller's (physical) or the touch
controls': typed on Android's keyboard where it comes up for the touch
controls, else on the chat's own */
static void chat_keyboard_begin(
	boolean physical)
{
	chat_keyboard.opening_buttons = physical ? halo_chat_pad_buttons_for_port(chat_input.controller) :
		halo_chat_pad_buttons();
	chat_keyboard.held = 0;
	if (!physical && halo_chat_system_keyboard(TRUE))
	{
		chat_input.system_keyboard = TRUE;
		error(_error_log, "chat: the system's keyboard opened");
		return;
	}
	chat_keyboard.open = TRUE;
	error(_error_log, "chat: the on-screen keyboard opened");
	chat_keyboard.row = 1;
	chat_keyboard.column = 0;
	chat_keyboard.shift = FALSE;
	chat_keyboard.symbols = FALSE;
	chat_keyboard.repeat_at = 0;
}

/* the system's keyboard's line: its keys come as a keyboard's
(network_chat_update), its Enter sends it; closed with back, or a tap
elsewhere, lets it go (the touch controls, B among them, hide meanwhile:
touch_input.c) */
static void chat_system_keyboard_update(
	void)
{
	float x;
	float y;

	if (halo_chat_system_keyboard_lost() || halo_chat_taps(&x, &y))
		chat_input_end();
}

unsigned char network_chat_keyboard_open(
	void)
{
	return chat_input.active && (chat_keyboard.open || chat_input.system_keyboard);
}

/* whether the game's view is out of sight: a menu up (the pause menu,
however it was opened), a cinematic, or the HUD hidden; the votes' keys do
nothing then, as their box is not drawn (network_votekick.c) */
static boolean chat_view_hidden(
	void)
{
	return ui_widgets_active() || cinematic_in_progress() || (hud_scripted_globals && !hud_scripted_globals->show_hud);
}

/* whether the chat is out of sight between rounds, where no view is drawn:
at the carnage report, a menu over it; in the lobby, whose menus are always
up, a text field or the game's on-screen keyboard typing (xinput_sdl.c) */
static boolean chat_between_rounds_hidden(
	void)
{
	if (chat_in_lobby())
		return halo_menu_text_typing() != 0;
	return ui_widgets_active();
}

/* whether the chat is out of sight, so that no line is typed nor shown: as
the view is, but in network co-op only a menu hides it, so that the players
talk through the cinematics and the HUD their scripts hide; between rounds,
as there */
static boolean chat_hidden(
	void)
{
	if (chat_between_rounds())
		return chat_between_rounds_hidden();
	if (network_coop_active())
		return ui_widgets_active();
	return chat_view_hidden();
}

/* the height of the bars a cinematic's letterbox draws across the top and
bottom of a view this high (an eighth of it each, all the way in:
cinematic_render), which the lines keep clear of */
static short chat_letterbox_height(
	short view_height)
{
	real amount;

	if (!cinematic_globals)
		return 0;
	amount = cinematic_globals->letterbox_amount;
	if (amount <= 0.0f)
		return 0;
	if (amount > 1.0f)
		amount = 1.0f;
	return (short)(amount * 0.125f * view_height + 1.0f);
}

/* the edge the lines are drawn from moved clear of a cinematic's letterbox,
which is drawn over the view after the HUD: below its top bar where the
lines go down from it (the touch controls'), above its bottom one where they
go up */
static short chat_edge_clear_of_letterbox(
	short edge,
	boolean down,
	short view_height)
{
	short bar = chat_letterbox_height(view_height);

	if (down)
		return (short)MAX(edge, bar);
	return (short)MIN(edge, view_height - bar);
}

/* whether this local player's view shows the line being typed: the typing
player's own, or, while a cinematic draws the first local player's view
alone for them all (main_game_render), that one; the line is still the
typing player's */
static boolean chat_typing_view(
	short local_player_index)
{
	if (local_player_index == controller_remap_local_player(chat_input.controller))
		return TRUE;
	return cinematic_in_progress() && local_player_index == local_player_get_next(NONE);
}

/* (the host) the machines in the game: one gone has its lines' count let go,
so a machine new to its slot starts afresh */
static void chat_host_update_rates(
	void)
{
	long machine_indices[MAXIMUM_CHAT_MACHINES];
	short count = distributed_client_machines(machine_indices, MAXIMUM_CHAT_MACHINES);
	boolean present[MAXIMUM_CHAT_MACHINES];
	short index;

	csmemset(present, 0, sizeof(present));
	for (index = 0; index < count; index++)
	{
		if (machine_indices[index] >= 0 && machine_indices[index] < MAXIMUM_CHAT_MACHINES)
			present[machine_indices[index]] = TRUE;
	}
	for (index = 0; index < MAXIMUM_CHAT_MACHINES; index++)
	{
		if (!present[index])
			chat_rates[index].started = FALSE;
	}
}

/* The command's opening press is not navigation, even when bound to B,
 * a channel direction or a key-repeat direction. */
static unsigned long chat_keyboard_buttons(unsigned long buttons)
{
	chat_keyboard.opening_buttons &= buttons;
	return buttons & ~chat_keyboard.opening_buttons;
}

static void chat_history_scroll(short steps)
{
	short limit = CHAT_MAXIMUM_LINES * CHAT_LINE_ROWS;

	if (chat_line_count)
		chat_history.steps = (short)PIN(chat_history.steps + steps, -limit, limit);
}

boolean network_chat_lobby_scroll(short x, short y, short steps)
{
	short right;

	if (!chat_in_lobby() || !chat_shown() || chat_hidden() || console_is_active())
		return FALSE;
	right = ui_widget_lobby_chat_right();
	if (!right || (!chat_input.active &&
		(x < CHAT_LOBBY_LEFT || x >= right + 4 || y < CHAT_LOBBY_TOP || y >= CHAT_SCREEN_HEIGHT)))
		return FALSE;
	chat_history_scroll(steps);
	return TRUE;
}

/* a direction held before the host's first count or through a menu
must not become a fresh press when the vote appears */
static void chat_vote_input(
	void)
{
	static unsigned long keys_held;
	static unsigned long pad_held;
	unsigned long keys = halo_keyboard_actions(0) & (FLAG(HALO_KEYBOARD_VOTE_YES) | FLAG(HALO_KEYBOARD_VOTE_NO));
	unsigned long pad = halo_chat_pad_buttons_for_port(0) & (FLAG(HALO_CHAT_PAD_LEFT) | FLAG(HALO_CHAT_PAD_RIGHT));
	unsigned long keys_pressed = keys & ~keys_held;
	unsigned long pad_pressed = pad & ~pad_held;

	keys_held = keys;
	pad_held = pad;
	if (!chat_network_game() || !game_in_progress() || chat_view_hidden() || chat_input.active || console_is_active())
		return;
	if (keys_pressed)
		network_vote_choose(TEST_FLAG(keys_pressed, HALO_KEYBOARD_VOTE_YES));
	else if (pad_pressed && network_vote_pad_open())
		network_vote_choose(TEST_FLAG(pad_pressed, HALO_CHAT_PAD_LEFT));
}

void network_chat_update(
	void)
{
	unsigned long held;
	unsigned long pressed;
	unsigned long pad = chat_keyboard_buttons(halo_chat_pad_buttons());
	unsigned long pad_pressed = pad & ~chat_keyboard.held;
	unsigned long now = system_milliseconds();
	short port, requested_port = NONE, requested_channel = _chat_channel_everyone;
	unsigned int chat_mask = (1u << PAD_CHAT) | (1u << PAD_TEAM_CHAT) | (1u << PAD_VEHICLE_CHAT);
	struct key_stroke key;
	boolean lobby = chat_in_lobby();
#ifdef HALO_WINDOWS
	boolean ime = FALSE;
#endif

	/* Drain every port even while typing, so another player's press is not
	 * replayed after this line closes. Keyboard and touch keep their path. */
	for (port = 0; port < 4; port++)
	{
		unsigned int actions = controller_remap_pressed(port, chat_mask);
		if (actions && requested_port == NONE)
		{
			requested_port = port;
			requested_channel = actions & (1u << PAD_CHAT) ? _chat_channel_everyone :
				actions & (1u << PAD_TEAM_CHAT) ? _chat_channel_team : _chat_channel_vehicle;
		}
	}

	chat_keyboard.held = pad;
	if (!lobby || !chat_in_game)
		csmemset(&chat_history, 0, sizeof(chat_history));
	/* (the host's settings: a client's as the host sends them in each round,
	and in the lobby; and the last network game's lines and counts let go as
	the next is joined, kept from a round to the lobby and the next round) */
	if (!chat_network_game())
	{
		chat_config.known = FALSE;
		chat_config.lobby_known = FALSE;
		chat_config.host_named = FALSE;
		chat_config.host_machine = 0;
		csmemset(&chat_lobby_config, 0, sizeof(chat_lobby_config));
		chat_in_game = FALSE;
	}
	else
	{
		if (!chat_in_game)
		{
			chat_in_game = TRUE;
			chat_line_count = 0;
			chat_scroll = 0;
			csmemset(chat_motion_sensors, 0, sizeof(chat_motion_sensors));
			chat_off_noticed = FALSE;
			csmemset(chat_rates, 0, sizeof(chat_rates));
		}
		if (lobby)
		{
			/* (a round's settings come again in the next) */
			chat_config.known = FALSE;
			if (chat_host())
				chat_host_update_lobby_config();
		}
		else if (chat_host())
		{
			chat_host_update_config();
		}
		if (chat_host())
			chat_host_update_rates();
	}
	/* (between rounds no player rides a vehicle; in the lobby the
	controller moves through the menus, so only the keyboard's T and Y
	begin a line there: halo_keyboard_menu_chat_actions) */
	if (lobby)
	{
		requested_port = NONE;
		pad_pressed = 0;
	}
	chat_vote_input();
	if (!chat_network_game() || (!game_in_progress() && !lobby) ||
		chat_speaker(TRUE) == NONE || !chat_shown() || chat_hidden() ||
		(chat_input.active && chat_input.physical && !controller_remap_connected(chat_input.controller)))
	{
		chat_input_end();
		chat_actions_held = 0;
		return;
	}
	if (!chat_input.active)
	{
		if (lobby && !console_is_active() && ui_widget_lobby_chat_right())
		{
			if (input_key_is_down(_key_page_up) == TRUE)
				chat_history_scroll(CHAT_PAGE_LINES);
			if (input_key_is_down(_key_page_down) == TRUE)
				chat_history_scroll(-CHAT_PAGE_LINES);
		}
		/* (in the menus, the carnage report's among them, the keyboard's
		chat keys alone: xinput_sdl.c) */
		held = (halo_keyboard_actions(0) | halo_keyboard_menu_chat_actions()) &
			(FLAG(HALO_KEYBOARD_CHAT) | FLAG(HALO_KEYBOARD_TEAM_CHAT));
		pressed = held & ~chat_actions_held;
		chat_actions_held = held;
		/* (or the controller's D-pad Up, the touch controls' too, which opens
		the on-screen keyboard; and the carnage report's CHAT on a
		touchscreen, Android's keyboard: touch_postgame.c) */
		if (touch_postgame_chat_pressed())
			pad_pressed |= FLAG(HALO_CHAT_PAD_UP);
		if ((pressed || requested_port != NONE || TEST_FLAG(pad_pressed, HALO_CHAT_PAD_UP)) && !console_is_active())
		{
			char const *refused = chat_refused(chat_place_config_flags(), "");

			if (refused)
			{
				if (!chat_off_noticed || now - chat_off_noticed_at >= CHAT_LINE_MILLISECONDS + CHAT_FADE_MILLISECONDS)
				{
					chat_off_noticed = TRUE;
					chat_off_noticed_at = now;
					chat_add_notice(refused);
				}
			}
			else if (pressed)
			{
				chat_input_begin(TEST_FLAG(pressed, HALO_KEYBOARD_CHAT) ? _chat_channel_everyone : _chat_channel_team, NONE, FALSE);
#ifdef HALO_WINDOWS
				if (chat_input.active)
					platform_chat_ime_set(TRUE);
#endif
			}
			else
			{
				chat_input_begin(requested_channel, requested_port, requested_port != NONE);
				if (!chat_input.active) return;
				chat_keyboard_begin(requested_port != NONE);
			}
		}
		return;
	}
	chat_actions_held = 0;
	/* (the console, opened over it, takes the keys) */
	if (console_is_active())
	{
#ifdef HALO_WINDOWS
		platform_chat_ime_set(FALSE);
#endif
		return;
	}
#ifdef HALO_WINDOWS
	if (!chat_keyboard.open && !chat_input.system_keyboard)
	{
		ime = platform_chat_ime_set(TRUE);
		if (ime)
			chat_ime_update();
	}
#endif
	if (chat_keyboard.open)
		chat_keyboard_update(pad_pressed, pad);
	else if (chat_input.system_keyboard)
		chat_system_keyboard_update();
	while (chat_input.active && input_get_key(&key))
	{
#ifdef HALO_WINDOWS
		if (ime)
			continue;
#endif
		switch (key.key_code)
		{
		case _key_escape:
			chat_input_end();
			break;
		case _key_return:
		case _keypad_enter:
			chat_send(chat_input.channel, chat_input.text, TRUE, TRUE);
			chat_input_end();
			break;
		/* (to everyone, the team, the vehicle, in turn) */
		case _key_tab:
			chat_input.channel = (short)((chat_input.channel + 1) % chat_channels());
			break;
		case _key_backspace:
			chat_input_delete();
			break;
		/* (back through the lines kept, and forward again) */
		case _key_page_up:
			chat_scroll = (short)(chat_scroll + CHAT_PAGE_LINES);
			break;
		case _key_page_down:
			chat_scroll = (short)(chat_scroll - CHAT_PAGE_LINES);
			break;
		/* (it opens the console, over the line: console.c) */
		case _key_backquote:
			break;
		default:
			/* (Ctrl+V pastes; Ctrl with another key types nothing) */
			if (TEST_FLAG(key.modifier_flags, CHAT_KEY_MODIFIER_CONTROL_BIT))
			{
				if (key.key_code == _key_v)
					chat_input_paste();
			}
			else if (key.ascii_code >= ' ' && key.ascii_code <= '~')
			{
				char typed[2];

				typed[0] = key.ascii_code;
				typed[1] = 0;
				chat_text_append(chat_input.text, typed);
			}
			break;
		}
	}
	/* (the mouse wheel's notches, up older; then within the lines kept) */
	if (chat_input.active)
		chat_scroll = (short)(chat_scroll + halo_chat_wheel_steps());
	if (lobby && chat_scroll && ui_widget_lobby_chat_right())
	{
		chat_history_scroll(chat_scroll);
		chat_scroll = 0;
	}
	chat_scroll = (short)PIN(chat_scroll, 0, MAX(chat_line_count - 1, 0));
}

short network_chat_controller(void)
{
	return chat_input.active && (chat_keyboard.open || chat_input.system_keyboard) ? chat_input.controller : NONE;
}

boolean network_chat_typing(
	void)
{
	return chat_input.active;
}

boolean network_chat_touch_offered(
	void)
{
	return chat_at_carnage_report() && chat_shown() && !chat_hidden() && !chat_input.active;
}

/* ---------- drawing */

void network_chat_note_motion_sensor(
	short local_player_index,
	short left,
	short top)
{
	if (local_player_index < 0 || local_player_index >= MAXIMUM_LOCAL_PLAYERS)
		return;
	chat_motion_sensors[local_player_index].valid = TRUE;
	chat_motion_sensors[local_player_index].left = left;
	chat_motion_sensors[local_player_index].top = top;
	chat_motion_sensors[local_player_index].view_width =
		(short)(render.camera.window_bounds.x1 - render.camera.window_bounds.x0);
	chat_motion_sensors[local_player_index].view_height =
		(short)(render.camera.window_bounds.y1 - render.camera.window_bounds.y0);
	chat_motion_sensors[local_player_index].players = local_player_count();
}

/* where the lines go (and the on-screen keyboard): at the top left, the
newest highest, where the touch controls hold the bottom left (Android, and
a browser whose touch controls are used: xinput_sdl.c) */
static boolean chat_touch_layout(
	void)
{
	return halo_chat_touch_layout() != 0;
}

/* whether the lines are all white, as Custom Edition draws them
(display.chat_style "white"), not in their teams' colours ("colors", or
anything else) */
static boolean chat_style_white(
	void)
{
	static boolean white;
	static unsigned long read_at = (unsigned long)-1;

	/* (read again when Settings changes it) */
	if (read_at != config_changes())
	{
		const char *style = config_string("display.chat_style");

		read_at = config_changes();
		white = style && chat_names_equal(style, "white");
	}
	return white;
}

/* a name's colour: its team's (a notice's a pale gold), the host's white,
or every name white */
static void chat_color(
	short color,
	boolean lobby,
	real alpha,
	real_argb_color *result)
{
	result->alpha = alpha;
	if (chat_style_white() || color == _chat_color_host)
	{
		result->red = result->green = result->blue = 1.0f;
	}
	else if (color == _chat_color_red)
	{
		result->red = lobby ? 1.0f : 0.86f;
		result->green = lobby ? 0.52f : 0.32f;
		result->blue = lobby ? 0.51f : 0.28f;
	}
	else if (color == _chat_color_notice)
	{
		result->red = lobby ? 1.0f : 0.93f;
		result->green = lobby ? 0.91f : 0.82f;
		result->blue = lobby ? 0.64f : 0.45f;
	}
	else
	{
		result->red = lobby ? 0.38f : 0.34f;
		result->green = lobby ? 0.73f : 0.51f;
		result->blue = lobby ? 1.0f : 0.86f;
	}
}

/* the message's colour: a pale blue, or white */
static void chat_text_color(
	boolean lobby,
	real alpha,
	real_argb_color *result)
{
	result->alpha = alpha;
	if (chat_style_white())
	{
		result->red = result->green = result->blue = 1.0f;
		return;
	}
	result->red = lobby ? 0.77f : 0.64f;
	result->green = lobby ? 0.91f : 0.75f;
	result->blue = lobby ? 1.0f : 0.87f;
}

#ifdef HALO_WINDOWS
/* the system font and regular HUD font share their baseline and the same
advances for measuring and drawing mixed lines */
static short chat_windows_string(rectangle2d const *bounds, wchar_t const *text,
	short count, real_argb_color const *color)
{
	wchar_t part[2 * CHAT_TEXT_SIZE];
	struct rasterizer_chat_character system_characters[NUMBEROF(part)];
	rectangle2d run = *bounds;
	long font_index = draw_string_get_font();
	short index = 0, system_count = 0;

	while (index < count)
	{
		short length = 0;
		rectangle2d measure = run;
		rectangle2d text_bounds, cursor_bounds;

		while (index < count)
		{
			word code = (word)text[index];

			if (code >= 0x80 && rasterizer_chat_character_width(font_index, code))
				break;
			part[length++] = code < 0x80 ? (wchar_t)code : L'?';
			index++;
		}
		if (length)
		{
			part[length] = 0;
			if (color)
				rasterizer_draw_unicode_string(&run, NULL, NULL, 0, part);
			measure.x1 = measure.y1 = SHORT_MAX;
			draw_unicode_string_compute_bounds(&measure, part, &text_bounds, &cursor_bounds);
			run.x0 = cursor_bounds.x0;
		}
		if (index < count)
		{
			word code = (word)text[index++];

			if (color)
			{
				system_characters[system_count].code = code;
				system_characters[system_count++].x = run.x0;
			}
			run.x0 += rasterizer_chat_character_width(font_index, code);
		}
	}
	if (system_count)
		rasterizer_draw_chat_characters(font_index, bounds, system_characters, system_count, color);
	return (short)(run.x0 - bounds->x0);
}
#endif

static void chat_draw_string(rectangle2d const *bounds, wchar_t const *text, real_argb_color const *color)
{
#ifdef HALO_WINDOWS
	short index, count = (short)ustrlen(text);

	for (index = 0; index < count; index++)
	{
		if ((word)text[index] >= 0x80)
		{
			chat_windows_string(bounds, text, count, color);
			return;
		}
	}
#endif
	rasterizer_draw_unicode_string(bounds, NULL, NULL, 0, text);
}

/* a string's soft shadow, down and right of it: copies in a translucent
black about its offset, which add up to a dark middle with a soft edge (the
text's own shadow, a hard copy a unit down and right, is not drawn) */
static void chat_draw_shadow(
	long font_index,
	rectangle2d const *bounds,
	wchar_t const *string,
	real alpha)
{
	static struct
	{
		short x;
		short y;
		real alpha;
	} const copies[] =
	{
		{ 1, 1, 0.45f },
		{ 2, 2, 0.35f },
		{ 2, 1, 0.25f },
		{ 1, 2, 0.25f },
		{ 3, 2, 0.12f },
		{ 2, 3, 0.12f },
		{ 3, 3, 0.10f },
	};
	short index;

	for (index = 0; index < (short)NUMBEROF(copies); index++)
	{
		real_argb_color color;
		rectangle2d shadow_bounds = *bounds;

		color.alpha = copies[index].alpha * alpha;
		color.red = color.green = color.blue = 0.0f;
		offset_rectangle2d(&shadow_bounds, copies[index].x, copies[index].y);
		draw_string_set_draw_mode(font_index, NONE, 0 /* left */, 0, &color);
		chat_draw_string(&shadow_bounds, string, &color);
	}
}

/* the width of a string's first count characters (NONE: all of it) as the
draw mode's font draws them, measured from bounds' left */
static short chat_string_width(
	rectangle2d const *bounds,
	wchar_t const *string,
	short count)
{
	wchar_t part[2 * CHAT_TEXT_SIZE];
	rectangle2d text_bounds;
	rectangle2d cursor_bounds;
	short index;

	for (index = 0; string[index] && (count == NONE || index < count) && index < (short)NUMBEROF(part) - 1; index++)
		part[index] = string[index];
	part[index] = 0;
	if (!index)
		return 0;
#ifdef HALO_WINDOWS
	{
		short character;

		for (character = 0; character < index; character++)
			if ((word)part[character] >= 0x80)
				return chat_windows_string(bounds, part, index, NULL);
	}
#endif
	draw_unicode_string_compute_bounds(bounds, part, &text_bounds, &cursor_bounds);
	return (short)(cursor_bounds.x0 - bounds->x0);
}

/* a line laid out in a column: its text's rows (each where it starts in the
text, and its characters), and the left of the text, after the name */
struct chat_layout
{
	short rows;
	short starts[CHAT_LINE_ROWS];
	short lengths[CHAT_LINE_ROWS];
	short text_left;
};

/* a line's text, from start, broken to fit width: the characters of its row
(at least one; at the last space that fits, where there is one) and the
spaces after them, which no row begins with */
static short chat_wrap_row(
	rectangle2d const *measure,
	wchar_t const *text,
	short start,
	short width,
	short *skip)
{
	short length;
	short low = 1;
	short high;
	short index;

	*skip = 0;
	for (length = 0; text[start + length]; length++)
		;
	if (chat_string_width(measure, text + start, NONE) <= width)
		return length;
	/* (the most characters that fit, at least one) */
	for (high = length; low < high;)
	{
		short middle = (short)((low + high + 1) / 2);

		if (chat_string_width(measure, text + start, middle) <= width)
			low = middle;
		else
			high = (short)(middle - 1);
	}
	for (index = low; index > 0 && text[start + index] != ' '; index--)
		;
	if (index > 0)
		low = index;
	while (text[start + low + *skip] == ' ')
		(*skip)++;
	return low;
}

/* a line (its name, "" for a notice, and its text) laid out from left to
right, in the draw mode's font, at most CHAT_LINE_ROWS rows */
static void chat_line_layout(
	short left,
	short right,
	short line_height,
	wchar_t const *name,
	wchar_t const *text,
	struct chat_layout *layout)
{
	rectangle2d measure;
	short start = 0;
	short width;

	measure.x0 = 0;
	measure.y0 = 0;
	measure.x1 = SHORT_MAX;
	measure.y1 = SHORT_MAX;
	layout->text_left = name[0] ? (short)(left + chat_string_width(&measure, name, NONE) + line_height / 4) : left;
	width = (short)(right - layout->text_left);
	layout->rows = 0;
	while (text[start] && layout->rows < CHAT_LINE_ROWS)
	{
		short skip = 0;
		short count = width > line_height ? chat_wrap_row(&measure, text, start, width, &skip) : (short)NONE;

		if (count == NONE)
			for (count = 0; text[start + count]; count++)
				;
		layout->starts[layout->rows] = start;
		layout->lengths[layout->rows] = count;
		layout->rows++;
		start = (short)(start + count + skip);
	}
	if (!layout->rows)
	{
		layout->starts[0] = 0;
		layout->lengths[0] = 0;
		layout->rows = 1;
	}
}

/* a row of a line: the name (row 0's, or none) in its colour, then that
row's text in its own, over their shadows; bounds' top and bottom the row's */
static void chat_draw_row(
	long font_index,
	rectangle2d const *bounds,
	wchar_t const *name,
	real_argb_color const *name_color,
	wchar_t const *text,
	short text_left,
	real_argb_color const *text_color,
	real alpha)
{
	rectangle2d text_bounds = *bounds;

	text_bounds.x0 = text_left;
	/* (the text's own shadow drawn clear: a colour of no alpha that is not
	0, which would be the text's black) */
	rasterizer_text_set_shadow_color(0x00000001);
	if (name && name[0])
		chat_draw_shadow(font_index, bounds, name, alpha);
	if (text[0])
		chat_draw_shadow(font_index, &text_bounds, text, alpha);
	if (name && name[0])
	{
		draw_string_set_draw_mode(font_index, NONE, 0 /* left */, 0, name_color);
		chat_draw_string(bounds, name, name_color);
	}
	if (text[0])
	{
		draw_string_set_draw_mode(font_index, NONE, 0 /* left */, 0, text_color);
		chat_draw_string(&text_bounds, text, text_color);
	}
	rasterizer_text_set_shadow_color(0);
}

/* a line laid out, drawn from the first visible row down */
static void chat_draw_layout(
	long font_index,
	struct chat_layout const *layout,
	short first,
	short left,
	short right,
	short top,
	short line_height,
	wchar_t const *name,
	real_argb_color const *name_color,
	wchar_t const *text,
	real_argb_color const *text_color,
	real alpha)
{
	short row;

	for (row = first; row < layout->rows; row++)
	{
		wchar_t part[CHAT_TEXT_SIZE + 2];
		rectangle2d bounds;
		short index;

		for (index = 0; index < layout->lengths[row] && index < (short)NUMBEROF(part) - 1; index++)
			part[index] = text[layout->starts[row] + index];
		part[index] = 0;
		bounds.x0 = left;
		bounds.x1 = right;
		bounds.y0 = (short)(top + (row - first) * line_height);
		bounds.y1 = (short)(bounds.y0 + line_height);
		chat_draw_row(font_index, &bounds, row ? NULL : name, name_color, part, layout->text_left, text_color, alpha);
	}
}

/* a line's UTF-8 text as drawn by the game's 16-bit text routines */
static short chat_line_text(
	char const *text,
	wchar_t *drawn,
	short size)
{
	short length = 0;
	long remaining = csstrlen(text);

	while (remaining && length < size - 1)
	{
		unsigned long code;
		short bytes = chat_utf8_character(text, remaining, &code);

		drawn[length++] = bytes && code <= 0xFFFF ? (wchar_t)code : L'?';
		text += bytes ? bytes : 1;
		remaining -= bytes ? bytes : 1;
	}
	drawn[length] = 0;
	return length;
}

/* a string as streamer mode shows it (text_filter.c), in place, at most size
with its end: the whole line's, before it wraps, so that a word spelled out
over two rows is seen (the rows are then drawn as they are) */
static void chat_filter_shown(
	wchar_t *string,
	short size)
{
	wchar_t const *shown = text_filter_unicode(string);
	short index;

	if (shown == string)
		return;
	for (index = 0; shown[index] && index < size - 1; index++)
		string[index] = shown[index];
	string[index] = 0;
}

/* a line's name as drawn: "Name:", "Name (team):" or "Name (vehicle):" */
static void chat_line_name(
	struct chat_line const *line,
	wchar_t *name,
	short size)
{
	wchar_t const *suffix = line->channel == _chat_channel_team ? L" (team):" :
		line->channel == _chat_channel_vehicle ? L" (vehicle):" : L":";
	wchar_t const *player_name = line->name;
	short length = 0;
	short index;

	for (index = 0; index < CHAT_NAME_SIZE && player_name[index] && length < size - 1; index++)
		name[length++] = player_name[index];
	for (index = 0; suffix[index] && length < size - 1; index++)
		name[length++] = suffix[index];
	name[length] = 0;
}

/* measure and draw exactly the same filtered text, including when a word
breaks across rows */
static void chat_message_layout(
	struct chat_line const *line,
	short left,
	short right,
	short line_height,
	wchar_t *name,
	wchar_t *text,
	struct chat_layout *layout)
{
	if (line->color == _chat_color_notice)
		name[0] = 0;
	else
		chat_line_name(line, name, CHAT_TEXT_SIZE);
	chat_line_text(line->text, text, CHAT_TEXT_SIZE);
	chat_filter_shown(name, CHAT_TEXT_SIZE);
	chat_filter_shown(text, CHAT_TEXT_SIZE);
	text_filter_suspend();
	chat_line_layout(left, right, line_height, name, text, layout);
	text_filter_resume();
}

/* the ring counts messages but scrolling counts rows. Keep the top
row still when the input takes or gives back the bottom row */
static void chat_history_position(short const *heights, short count, short shown)
{
	short skipped = 0;
	short total = 0;
	short index;

	for (index = 0; index < count; index++)
	{
		total += heights[index];
		if (index < chat_history.messages)
			skipped += heights[index];
		else if (index == chat_history.messages)
			skipped += MIN(chat_history.rows, heights[index] - 1);
	}
	if (skipped)
		skipped += chat_history.shown - shown;
	skipped = (short)PIN(skipped + chat_history.steps, 0, MAX(0, total - shown));
	chat_history.skipped = skipped;
	chat_history.total = total;
	for (index = 0; index < count && skipped >= heights[index]; index++)
		skipped -= heights[index];
	chat_history.messages = index;
	chat_history.rows = skipped;
	chat_history.shown = shown;
	chat_history.steps = 0;
}

/* offscreen messages need measuring only when a change can move
the row the player is reading */
static void chat_history_update(short left, short right, short line_height, short shown)
{
	short heights[CHAT_MAXIMUM_LINES];
	short index;

	if (!chat_history.steps)
	{
		if (!chat_history.rows && !chat_history.messages)
			return;
		if (chat_history.shown == shown && chat_history.width == right - left &&
			chat_history.settings == config_changes())
			return;
	}
	for (index = 0; index < chat_line_count; index++)
	{
		struct chat_line const *line =
			&chat_lines[(chat_newest_line - index + CHAT_MAXIMUM_LINES) % CHAT_MAXIMUM_LINES];
		wchar_t name[CHAT_TEXT_SIZE], text[CHAT_TEXT_SIZE];
		struct chat_layout layout;

		chat_message_layout(line, left, right, line_height, name, text, &layout);
		heights[index] = layout.rows;
	}
	chat_history_position(heights, chat_line_count, shown);
	chat_history.width = (short)(right - left);
	chat_history.settings = config_changes();
}

static void chat_history_draw_scrollbar(short right)
{
	if (chat_history.skipped > 0)
	{
		short height = chat_history.shown * CHAT_LOBBY_ROW_HEIGHT;
		short size = (short)MAX(4, height * chat_history.shown / chat_history.total);
		short offset = (short)((height - size) * chat_history.skipped / (chat_history.total - chat_history.shown));
		rectangle2d thumb;

		thumb.x0 = right + 2;
		thumb.x1 = right + 4;
		thumb.y1 = CHAT_LOBBY_BOTTOM - offset - (CHAT_LINES_SHOWN_SCREEN - chat_history.shown) * CHAT_LOBBY_ROW_HEIGHT;
		thumb.y0 = thumb.y1 - size;
		draw_quad(&thumb, 0xFF398ED6);
	}
}

/* the on-screen keyboard, at the window's bottom right (with the touch
controls in the middle, between them: chat_touch_layout), the key picked
lit; where its keys are kept, for taps */
static void chat_keyboard_draw(
	long font_index,
	rectangle2d const *window,
	short line_height)
{
	short percent = chat_touch_layout() ? CHAT_KEYBOARD_WIDTH_PERCENT_ANDROID : CHAT_KEYBOARD_WIDTH_PERCENT;
	short window_width = (short)(window->x1 - window->x0);
	short window_height = (short)(window->y1 - window->y0);
	short key_width = (short)(window_width * percent / 100 / CHAT_KEYBOARD_COLUMNS);
	short key_height = (short)MAX(key_width * 3 / 4, line_height + 4);
	rectangle2d keys;
	rectangle2d panel;
	short row;

	if (window_width <= 0 || window_height <= 0 || key_width <= 4)
		return;
	if (chat_touch_layout())
		keys.x0 = (short)((window->x0 + window->x1 - key_width * CHAT_KEYBOARD_COLUMNS) / 2);
	else
		keys.x0 = (short)(window->x1 - window_width / 25 - key_width * CHAT_KEYBOARD_COLUMNS);
	keys.x1 = (short)(keys.x0 + key_width * CHAT_KEYBOARD_COLUMNS);
	keys.y1 = (short)(window->y1 - line_height);
	keys.y0 = (short)(keys.y1 - key_height * CHAT_KEYBOARD_ROWS);
	panel = keys;
	panel.x0 -= 4;
	panel.y0 -= 4;
	panel.x1 += 4;
	panel.y1 += 4;
	draw_quad(&panel, 0xA0000000);
	for (row = 0; row < CHAT_KEYBOARD_ROWS; row++)
	{
		short span = row == CHAT_KEYBOARD_ROWS - 1 ? CHAT_KEYBOARD_WIDE_COLUMNS : 1;
		short column;

		for (column = 0; column < CHAT_KEYBOARD_COLUMNS; column += span)
		{
			boolean picked = row == chat_keyboard.row && column == chat_keyboard.column;
			boolean lit = row == CHAT_KEYBOARD_ROWS - 1 && column / span == _chat_key_shift && chat_keyboard.shift;
			real_argb_color color = { 1.0f, 1.0f, 1.0f, 1.0f };
			rectangle2d key;
			rectangle2d bounds;
			wchar_t label[8] = { 0 };

			key.x0 = (short)(keys.x0 + column * key_width + 2);
			key.x1 = (short)(keys.x0 + (column + span) * key_width - 2);
			key.y0 = (short)(keys.y0 + row * key_height + 2);
			key.y1 = (short)(keys.y0 + (row + 1) * key_height - 2);
			draw_quad(&key, picked ? 0xF05682DC : lit ? 0xC0406090 : 0x90283848);
			if (row < CHAT_KEYBOARD_ROWS - 1)
			{
				label[0] = (wchar_t)(unsigned char)chat_keyboard_character(chat_keyboard.symbols ? chat_keyboard_symbols :
					chat_keyboard_letters, row, column, chat_keyboard.shift);
			}
			else
			{
				static wchar_t const *const wide[NUMBER_OF_CHAT_WIDE_KEYS] =
					{ L"Aa", L"#+=", L"space", L"DEL", L"SEND" };
				wchar_t const *text = column / span == _chat_key_symbols && chat_keyboard.symbols ? L"ABC" :
					wide[column / span];
				short index;

				for (index = 0; text[index] && index < (short)NUMBEROF(label) - 1; index++)
					label[index] = text[index];
			}
			bounds = key;
			bounds.y0 = (short)(key.y0 + (key.y1 - key.y0 - line_height) / 2);
			bounds.y1 = (short)(bounds.y0 + line_height);
			draw_string_set_draw_mode(font_index, NONE, 2 /* centred */, 0, &color);
			rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, label);
		}
	}
	/* (in thousandths of the viewport, which fills the screen as a tap's
	place is of it: the window inside it can be smaller, as on Android; the
	keys are drawn from the viewport's top left, between rounds moved with the
	menus: halo_screen_ui_offset) */
	{
		short viewport_width = (short)(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0);
		short viewport_height = (short)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);
		short shift = (short)halo_screen_ui_offset_current();

		if (viewport_width <= 0 || viewport_height <= 0)
			return;
		chat_keyboard.drawn = TRUE;
		chat_keyboard.left = (short)((keys.x0 + shift) * 1000 / viewport_width);
		chat_keyboard.right = (short)((keys.x1 + shift) * 1000 / viewport_width);
		chat_keyboard.top = (short)(keys.y0 * 1000 / viewport_height);
		chat_keyboard.bottom = (short)(keys.y1 * 1000 / viewport_height);
	}
}

/* the lines drawn in a window, from a column's left to its right at scale,
from an edge (down from it, the touch controls', or up from it), rows of them
at most, the newest nearest it: those a local player hears, or (NONE) every
one kept; and while typing, the line typed first (and the on-screen keyboard,
open, at the window's bottom right) */
static void chat_draw_lines(
	long font_index,
	rectangle2d window,
	short view_height,
	short local_player_index,
	boolean typing,
	boolean lobby,
	boolean down,
	short left,
	short right,
	short edge,
	short rows,
	real scale,
	short line_height)
{
	unsigned long now = system_milliseconds();
	real_argb_color text_color;
	short index;
	short skipped = 0;
	short message_rows;
	/* the point the lines are scaled about */
	short anchor;

	/* (laid out at the font's size, the column as much wider; drawn scaled
	about its corner where the lines start, the bottom left, or the top left
	with the touch controls) */
	right = (short)(left + (right - left) / scale);
	anchor = edge;
	rasterizer_text_set_scale(scale, (real)left, (real)anchor);
	if (typing)
	{
		real_argb_color color;
		struct chat_layout layout;
		wchar_t text[CHAT_TEXT_SIZE + 2];
		wchar_t const *prompt = chat_input.channel == _chat_channel_team ? L"Say to team:" :
			chat_input.channel == _chat_channel_vehicle ? L"Say to vehicle:" : L"Say:";
		short length;
		short start = 0;

		if (lobby)
			prompt = chat_input.channel == _chat_channel_team ? L"Team:" : L"All:";
		length = chat_line_text(chat_input.text, text, CHAT_TEXT_SIZE);
#ifdef HALO_WINDOWS
		if (!chat_keyboard.open && !chat_input.system_keyboard)
		{
			char composition[CHAT_TEXT_SIZE];
			char preview[CHAT_TEXT_SIZE];

			platform_chat_ime_preview(composition, sizeof(composition));
			if (composition[0])
			{
				csmemcpy(preview, chat_input.text, sizeof(preview));
				chat_text_append(preview, composition);
				length = chat_line_text(preview, text, CHAT_TEXT_SIZE);
			}
		}
#endif
		text[length] = (now / CHAT_CARET_MILLISECONDS) % 2 == 0 ? '_' : ' ';
		text[length + 1] = 0;
		chat_color(lobby ? _chat_color_notice : _chat_color_blue, lobby, 1.0f, &color);
		chat_text_color(lobby, 1.0f, &text_color);
		draw_string_set_draw_mode(font_index, NONE, 0 /* left */, 0, &color);
		/* (what the player types is measured and drawn as it is: text_filter.c) */
		text_filter_suspend();
		/* (one row: its end, with the caret, where the whole is wider) */
		chat_line_layout(left, SHORT_MAX, line_height, prompt, text, &layout);
		{
			rectangle2d measure;
			short width = (short)(right - layout.text_left);
			short high = length;

			measure.x0 = 0;
			measure.y0 = 0;
			measure.x1 = SHORT_MAX;
			measure.y1 = SHORT_MAX;
			while (start < high)
			{
				short middle = (short)((start + high) / 2);

				if (chat_string_width(&measure, text + middle, NONE) <= width)
					high = middle;
				else
					start = (short)(middle + 1);
			}
		}
		layout.rows = 1;
		layout.starts[0] = start;
		layout.lengths[0] = (short)(length + 1 - start);
		chat_draw_layout(font_index, &layout, 0, left, right, down ? edge : (short)(edge - line_height), line_height,
			prompt, &color, text, &text_color, 1.0f);
		text_filter_resume();
		edge = (short)(edge + (down ? line_height : -line_height));
		rows--;
		if (chat_keyboard.open)
		{
			/* (the on-screen keyboard at its own size, above the letterbox's
			bottom bar) */
			rectangle2d keyboard_window = window;

			keyboard_window.y1 = chat_edge_clear_of_letterbox(window.y1, FALSE, view_height);
			rasterizer_text_set_scale(1.0f, 0.0f, 0.0f);
			chat_keyboard_draw(font_index, &keyboard_window, line_height);
			rasterizer_text_set_scale(scale, (real)left, (real)anchor);
		}
		/* (scrolled back: a row saying newer lines are below) */
		if (!lobby && chat_scroll > 0 && rows > 0)
		{
			wchar_t const *hint = L"(Page Down: newer lines)";
			wchar_t empty[1] = { 0 };

			chat_text_color(FALSE, 0.6f, &text_color);
			draw_string_set_draw_mode(font_index, NONE, 0 /* left */, 0, &text_color);
			chat_line_layout(left, right, line_height, empty, hint, &layout);
			layout.rows = 1;
			chat_draw_layout(font_index, &layout, 0, left, right, down ? edge : (short)(edge - line_height), line_height,
				empty, &text_color, hint, &text_color, 0.6f);
			edge = (short)(edge + (down ? line_height : -line_height));
			rows--;
		}
	}
	if (lobby)
	{
		chat_text_color(TRUE, 1.0f, &text_color);
		draw_string_set_draw_mode(font_index, NONE, 0 /* left */, 0, &text_color);
		chat_history_update(left, right, line_height, rows);
	}
	message_rows = rows;
	for (index = lobby ? chat_history.messages : 0; index < chat_line_count && rows > 0; index++)
	{
		struct chat_line const *line =
			&chat_lines[(chat_newest_line - index + CHAT_MAXIMUM_LINES) % CHAT_MAXIMUM_LINES];
		real alpha = lobby ? 1.0f : chat_line_alpha(now - line->time, typing);
		/* (a name and its " (vehicle):" fit as a notice's text does) */
		wchar_t name[CHAT_TEXT_SIZE];
		wchar_t text[CHAT_TEXT_SIZE];
		real_argb_color color;
		struct chat_layout layout;
		short first = 0;
		short visible;

		/* (the older ones have faded too) */
		if (alpha <= 0.0f)
			break;
		/* (this view's player hears it) */
		if (local_player_index != NONE && !TEST_FLAG(line->hearers, local_player_index))
			continue;
		/* (scrolled past while typing: Page Up) */
		if (!lobby && typing && skipped < chat_scroll)
		{
			skipped++;
			continue;
		}
		/* (a notice's text alone, in its colour) */
		chat_color(line->color, lobby, alpha, &color);
		if (line->color == _chat_color_notice)
			text_color = color;
		else
			chat_text_color(lobby, alpha, &text_color);
		draw_string_set_draw_mode(font_index, NONE, 0 /* left */, 0, &color);
		chat_message_layout(line, left, right, line_height, name, text, &layout);
		if (lobby)
		{
			if (index == chat_history.messages)
				layout.rows = (short)MAX(0, layout.rows - chat_history.rows);
			first = (short)MAX(0, layout.rows - rows);
		}
		else if (layout.rows > rows)
		{
			/* (a full feed can leave less than one wrapped message on
			touchscreens. Keep its name and first rows until the feed clears) */
			if (!down || rows != message_rows)
				break;
			layout.rows = rows;
		}
		visible = (short)(layout.rows - first);
		text_filter_suspend();
		chat_draw_layout(font_index, &layout, first, left, right, down ? edge : (short)(edge - visible * line_height),
			line_height, name, &color, text, &text_color, alpha);
		text_filter_resume();
		edge = (short)(edge + (down ? 1 : -1) * visible * line_height);
		rows = (short)(rows - visible);
	}
	rasterizer_text_set_scale(1.0f, 0.0f, 0.0f);
}

/* the map places its own messages. Keep the chat above a low feed or
below a high one, leaving room for the controls unless the player is typing */
static void chat_clear_of_hud_messages(
	rectangle2d *column,
	short *rows,
	short line_height,
	boolean typing)
{
	rectangle2d const *messages = hud_messaging_port_bounds();
	long above, below, shift;

	*rows = (short)MIN(*rows, MAX(0, (column->y1 - column->y0) / line_height));
	if (!messages || messages->x0 >= column->x1 || messages->x1 <= column->x0 ||
		messages->y1 <= column->y0 || messages->y0 >= column->y0 + *rows * line_height)
		return;

	above = (messages->y0 - column->y0) / line_height;
	below = (column->y1 - messages->y1) / line_height;
	if (above >= CHAT_LINES_SHOWN_ANDROID_LEAST || above >= below)
	{
		/* (if neither side fits even one row, keep the prompt in view) */
		if (above > 0)
			*rows = (short)above;
		return;
	}
	if (below <= 0)
		return;
	shift = messages->y1 - column->y0;
	if (!typing)
	{
		*rows = (short)MAX(*rows - (shift + line_height - 1) / line_height,
			CHAT_LINES_SHOWN_ANDROID_LEAST);
	}
	*rows = (short)MIN(*rows, below);
	column->y0 = messages->y1;
}

void network_chat_draw(
	short local_player_index)
{
	long font_index = hud_get_font_index();
	boolean speaker = chat_input.active ? chat_typing_view(local_player_index) :
		local_player_index == local_player_get_next(NONE);
	boolean typing = speaker && chat_input.active && !console_is_active();
	boolean touch = chat_touch_layout();
	rectangle2d window = render.camera.window_bounds;
	short view_height = (short)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);
	struct font_header *font;
	short line_height;
	short window_width;
	short left;
	short right;
	/* the edge the lines are drawn from (down from it with the touch
	controls, up from it without), and the rows of them */
	short edge;
	short rows;
	real scale;

	/* (between rounds they are drawn over the screen: network_chat_draw_screen) */
	if (!chat_network_game() || chat_between_rounds() || !chat_shown() || chat_hidden() || font_index == NONE ||
		local_player_index < 0 || local_player_index >= MAXIMUM_LOCAL_PLAYERS || (!chat_line_count && !typing))
	{
		return;
	}
	offset_rectangle2d(&window, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
	window_width = (short)(window.x1 - window.x0);
	font = font_definition_get(font_index);
	line_height = font->ascending_height + font->descending_height + font->leading_height;
	if (line_height <= 0 || window_width <= 0)
		return;
	scale = touch ? 1.0f : CHAT_TEXT_SCALE;
	/* (above the motion sensor, a little in from its left, the newest
	lowest: where it was last drawn in a view of this size, drawn now or not
	(a dead player's is not); where it has not been, about where it would be) */
	if (chat_motion_sensors[local_player_index].valid &&
		chat_motion_sensors[local_player_index].view_width == window_width &&
		chat_motion_sensors[local_player_index].view_height == (short)(window.y1 - window.y0) &&
		chat_motion_sensors[local_player_index].players == local_player_count())
	{
		left = (short)(chat_motion_sensors[local_player_index].left + line_height * scale / 2);
		edge = (short)(chat_motion_sensors[local_player_index].top - line_height * scale / 2);
	}
	else
	{
		real hud_scale = hud_globals_get_scale(local_player_count() > 1);

		left = (short)(window.x0 + CHAT_FALLBACK_LEFT_UNITS * hud_scale);
		edge = (short)(window.y1 - CHAT_FALLBACK_BOTTOM_UNITS * hud_scale);
	}
	right = (short)MAX(window.x0 + window_width * CHAT_COLUMN_PERCENT / 100, left + 8 * line_height);
	rows = local_player_count() > 1 ? CHAT_LINES_SHOWN_SPLIT : CHAT_LINES_SHOWN;
	if (touch)
	{
		/* (the touch controls' stick and buttons are at the bottom left: the
		lines go at the top left, under the weapon's panel, in the same column,
		the newest highest, as wide as the view) */
		edge = (short)(window.y0 + CHAT_TOP_UNITS * hud_globals_get_scale(local_player_count() > 1));
		right = (short)(window.x1 - line_height);
		rows = CHAT_LINES_SHOWN_ANDROID;
	}
	right = (short)MIN(right, window.x1);
	edge = chat_edge_clear_of_letterbox(edge, touch, view_height);
	if (touch)
	{
		rectangle2d column;

		set_rectangle2d(&column, left, edge, right, chat_edge_clear_of_letterbox(window.y1, FALSE, view_height));
		chat_clear_of_hud_messages(&column, &rows, line_height, typing);
		edge = column.y0;
	}
	chat_draw_lines(font_index, window, view_height, local_player_index, typing, FALSE, touch, left, right, edge, rows, scale,
		line_height);
}

/* (render.c) between a network game's rounds, where no view nor HUD is
drawn (its carnage report, and its lobby's menus): the lines over the screen,
in the menus' 640 by 480 (drawn with their offset: halo_screen_ui_offset)
and their small font, once a frame */
void network_chat_draw_screen(
	void)
{
	static long drawn_frame = NONE;
	long font_index;
	boolean typing = chat_input.active && !console_is_active();
	/* (with the touch controls, while a line is typed, at the top left, going
	down: the keyboard is at the bottom) */
	boolean down;
	rectangle2d window;
	struct font_header *font;
	short line_height;
	short edge;
	short lobby_right;

	if (!chat_between_rounds() || !chat_shown() || chat_hidden() || (!chat_line_count && !typing) ||
		render.frame_index == drawn_frame)
	{
		return;
	}
	drawn_frame = render.frame_index;
	lobby_right = chat_in_lobby() ? ui_widget_lobby_chat_right() : 0;
	down = !lobby_right && chat_input.active && chat_touch_layout();
	font_index = tag_loaded(FONT_GROUP_TAG, "ui\\small_ui");
	if (font_index == NONE)
		font_index = hud_get_font_index();
	if (font_index == NONE)
		return;
	font = font_definition_get(font_index);
	line_height = font->ascending_height + font->descending_height + font->leading_height;
	if (line_height <= 0)
		return;
	window.x0 = 0;
	window.y0 = 0;
	window.x1 = CHAT_SCREEN_WIDTH;
	window.y1 = CHAT_SCREEN_HEIGHT;
	if (lobby_right)
	{
		real scale;

		/* (the small menu font has two units of leading that would
		push the fourth row outside the footer) */
		line_height = MAX(1, line_height - 2);
		scale = (real)CHAT_LOBBY_ROW_HEIGHT / line_height;

		chat_draw_lines(font_index, window, CHAT_SCREEN_HEIGHT, NONE, typing, TRUE, FALSE,
			CHAT_LOBBY_LEFT, lobby_right, CHAT_LOBBY_BOTTOM, CHAT_LINES_SHOWN_SCREEN, scale, line_height);
		chat_history_draw_scrollbar(lobby_right);
		return;
	}
	/* (at the bottom left, under the menus' line above their buttons and
	left of them, the newest lowest; above the carnage report's buttons on a
	touchscreen) */
	if (down)
		edge = CHAT_SCREEN_TOP;
	else if (chat_at_carnage_report() && touch_postgame_showing())
		edge = CHAT_SCREEN_BOTTOM_TOUCH_BUTTONS;
	else
		edge = CHAT_SCREEN_BOTTOM;
	chat_draw_lines(font_index, window, CHAT_SCREEN_HEIGHT, NONE, typing, FALSE, down, CHAT_SCREEN_LEFT,
		down ? CHAT_SCREEN_WIDTH - CHAT_SCREEN_LEFT : CHAT_SCREEN_RIGHT, edge, CHAT_LINES_SHOWN_SCREEN,
		CHAT_SCREEN_TEXT_SCALE, line_height);
}
