/*
NETWORK_CHAT.H

The text chat of network games (network_chat.c): what the main loop, the
HUD (hud.c, hud_unit.c), the keyboard (xinput_sdl.c) and the netcode ask of
it.
*/

#ifndef __NETWORK_CHAT_H
#define __NETWORK_CHAT_H
#pragma once

/* ---------- constants */

/* who a line is to */
enum
{
	_chat_channel_everyone,
	_chat_channel_team,
	/* those riding in the sender's vehicle */
	_chat_channel_vehicle,
	NUMBER_OF_CHAT_CHANNELS
};

/* ---------- prototypes/NETWORK_CHAT.C */

/* every frame (main.c): the keys that start typing a line, and those typed */
void network_chat_update(void);
void network_chat_send_config(long machine_index);
/* (a dedicated server) whether a player's name has words its word filter
keeps out at the door (server.chat_filter "block") */
boolean network_chat_name_blocked(wchar_t const *name, short length);
/* the first local player says a line to a channel, as if typed and sent;
the automated tests' (network_test.c) */
void network_chat_say(short channel, char const *text);
/* a notice of the host's (network_distributed.c's _distributed_message_notice:
the MOTD, the votes', a kick's) shown to this machine's players: among the
chat's lines, in its notice colour (in more than one when it is longer than
one holds), or with the chat not shown, as a red line of the console's,
whatever game.console_log says */
void network_chat_host_notice(char const *text);
/* (the host of a network game) a notice among every machine's chat lines,
its own too, shown only where the chat is shown (display.text_chat), as the
host's chat notices are: the game's announcements (Infection's, the
multi-kills') */
void network_chat_host_say(char const *text);
/* (the host of a network game) such a notice to one player alone: among their
machine's chat lines (a client's, as the host's replies to it are), or the
host's own for its own player; a bot's to no one */
void network_chat_host_say_to_player(long player_index, char const *text);
/* an ASCII roster notice to everyone except the named machine (NONE for everyone) */
void network_chat_player_notice(char const *text, long excluded_machine);
struct player_datum;
boolean network_chat_shows_player_leave(struct player_datum const *player);
/* ... sent past this machine's own checks of the host's settings, as a
changed build could send it, for the host to refuse (network_test.c) */
void network_chat_say_unchecked(short channel, char const *text);
/* whether a line is being typed: the keyboard types into it, and drives no
player (xinput_sdl.c), as with the console */
boolean network_chat_typing(void);
/* Physical controller owning the on-screen keyboard, or NONE. */
short network_chat_controller(void);
/* (hud_unit.c) where the local player's motion sensor was drawn: its left
and the top of its circle, in the window's units */
void network_chat_note_motion_sensor(short local_player_index, short left, short top);
/* (hud.c, in the HUD of each local player's view) the lines that view's
player hears, above the motion sensor (with the touch controls, under the
weapon's panel at the top left), and in the first local player's the one
being typed */
void network_chat_draw(short local_player_index);
/* (render.c, over the carnage report and the lobby's menus, with the menus'
offset) between a network game's rounds, where no view nor HUD is drawn: the
lines, and the one being typed, over the screen at its bottom left (with
the touch controls, while a line is typed, at its top left) */
void network_chat_draw_screen(void);
/* whether the lobby's chat took the wheel or a drag at the menu point */
boolean network_chat_lobby_scroll(short x, short y, short steps);
/* the machine hosting the lobby, or NONE until one is named */
short network_chat_lobby_host_machine(void);
/* (network_server_message_handler.c) a single line up from a client,
in the lobby or on the round's stream at the carnage report */
boolean network_chat_is_client_line(word const *message, word size, boolean lobby);
/* (network_distributed.c) the text chat's messages in the lobby
(_distributed_message_lobby_chat_*): whether a message is one, and handled,
from a client's machine (the host) or the host (NONE: a client), over its
connection's stream or not */
/* (touch_postgame.c) whether the carnage report's CHAT is offered: a
network game's, its chat shown and no line typed */
boolean network_chat_touch_offered(void);
boolean network_chat_handles_lobby_message(word const *message, word size);
void network_chat_handle_lobby_message(long machine_index, word const *message, word size, boolean from_stream);
/* (the host) the minutes a player (absolute index) is muted for everyone;
0 for none */
short network_chat_host_mute_minutes(short player_index);
/* (the host: the scoreboard) a player (absolute index) muted for everyone,
their lines and their voice, for /mute's minutes when it gives none (every
machine told), or unmuted */
void network_chat_host_mute(short player_index, boolean mute);
/* (the host: a dedicated server's mute and unmute commands,
server_commands.c) a player's name (ASCII, 11 characters) muted for everyone
for minutes (0: /mute's), every machine told, or unmuted: FALSE if it could
not be */
boolean network_chat_host_mute_named(char const *name, short minutes, boolean mute);
/* (the host: network_voice.c) whether a player's name (the network game's,
in the lobby too; at most 12 characters, ended or not) is muted for everyone:
their machine's voice goes no further */
boolean network_chat_host_name_muted(wchar_t const *name);

#endif // __NETWORK_CHAT_H
