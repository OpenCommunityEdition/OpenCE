/*
P2P_DISCORD.C

Discord invites for internet play (p2p.c), through the Discord desktop
client's local RPC socket (a Unix socket, or a named pipe on Windows):
while hosting, the game's activity carries a private party whose join
secret is the invite, so the host can send it with Discord's "Invite to
Join" and whoever accepts it joins. Discord only hands the secret to people
the host invited (asking to join goes unanswered). The activity's lines,
players and timer are what the game says it is playing (p2p_set_presence:
port/linux/game/discord_presence.c). With discord.show_server off, the
activity has no party and no invite.

It goes through the Discord application in discord.application_id
(config.toml; the project's by default), whose name is what Discord shows
as being played. Without one, or without Discord running, invites are still
links (p2p.c).

The protocol: frames of a little-endian opcode and length, then JSON. The
handshake (opcode 0) names the application; commands and events are opcode
1; 2 closes; 3 and 4 are ping and pong. Nothing here waits for Discord (the
p2p thread holds its lock, which the game's threads take): what it does not
take at once waits in a buffer, and a client that lets that fill up is
disconnected.
*/

#include "platform.h"
#include "posix.h"
#include "port_config.h"
#include "p2p_internal.h"

#include <stdio.h>
#include <string.h>

enum
{
	RETRY_INTERVAL = 20000,
	/* (Discord takes 5 activities in 20 seconds: the latest is sent, no
	sooner than this after the one before) */
	ACTIVITY_INTERVAL = 5000,
	/* a timer moved by more than this is sent again (a game's time and the
	clock drift apart) */
	TIMER_SLACK_SECONDS = 3,
	BUFFER_SIZE = 16384,

	_opcode_handshake = 0,
	_opcode_frame,
	_opcode_close,
	_opcode_ping,
	_opcode_pong,
};

static struct
{
	int checked;
	int enabled;
	char application[32];
	int handle;
	int ready;
	unsigned long attempt_time;
	int attempted;
	unsigned long nonce;
	unsigned char input[BUFFER_SIZE];
	int input_size;
	unsigned char output[BUFFER_SIZE];
	int output_size;
	int output_has_visible_activity;

	/* what to show: the game's presence, and an invite while hosting;
	changed marks it for sending, which sent_time paces */
	struct p2p_discord_activity presence;
	int presence_shows_server;
	int hosting;
	char secret[P2P_DISCORD_SECRET_SIZE];
	int player_count;
	int maximum_player_count;
	int changed;
	int sent;
	unsigned long sent_time;

	/* the Discord user signed in to the client (its READY), as told: an id
	of digits, a name of the letters, digits and marks Discord's allow (a
	host logs them, for a player it drops for cheating) */
	char user_id[P2P_DISCORD_ID_SIZE];
	char user_name[P2P_DISCORD_NAME_SIZE];
} discord = { .handle = -1 };

/* the text kept of a Discord user's id or name: of the characters allowed
(the rest left out), no longer than the size (and ended) */
void p2p_discord_sanitize(char *destination, int size, const char *source, int name)
{
	int length = 0;

	for (; source && *source && length < size - 1; source++)
	{
		char character = *source;

		if ((character >= '0' && character <= '9') ||
			(name && ((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
				character == '_' || character == '.' || character == '-')))
		{
			destination[length++] = character;
		}
	}
	destination[length] = 0;
}

/* the Discord user signed in, as told (empty if none); under p2p_lock */
void p2p_discord_user(char *id, int id_size, char *name, int name_size)
{
	p2p_discord_sanitize(id, id_size, discord.user_id, 0);
	p2p_discord_sanitize(name, name_size, discord.user_name, 1);
}

static void discord_close(void)
{
	if (discord.handle >= 0)
		posix_discord_close(discord.handle);
	discord.handle = -1;
	discord.ready = 0;
	discord.input_size = 0;
	discord.output_size = 0;
	discord.output_has_visible_activity = 0;
}

/* what can be written now */
static void discord_flush(void)
{
	while (discord.handle >= 0 && discord.output_size > 0)
	{
		int written;

		/* A partial frame cannot be retracted or replaced on the same stream. */
		if (discord.output_has_visible_activity && !config_boolean("discord.show_server"))
		{
			discord_close();
			discord.attempted = 0;
			return;
		}
		written = posix_discord_write(discord.handle, discord.output, discord.output_size);

		if (written < 0)
		{
			discord_close();
			return;
		}
		if (!written)
			return;
		memmove(discord.output, discord.output + written, (size_t)(discord.output_size - written));
		discord.output_size -= written;
	}
	discord.output_has_visible_activity = 0;
}

static void discord_send(int opcode, const char *json, int size)
{
	unsigned char *frame;

	if (discord.handle < 0 || size > 2048)
		return;
	if (discord.output_size + 8 + size > BUFFER_SIZE)
	{
		platform_log("Internet play: Discord is not responding; disconnected from it");
		discord_close();
		return;
	}
	frame = discord.output + discord.output_size;
	frame[0] = (unsigned char)opcode;
	frame[1] = frame[2] = frame[3] = 0;
	frame[4] = (unsigned char)size;
	frame[5] = (unsigned char)(size >> 8);
	frame[6] = frame[7] = 0;
	memcpy(frame + 8, json, (size_t)size);
	discord.output_size += 8 + size;
	discord_flush();
}

/* text added to json at *length, as a JSON string's characters if escaped
(quotes and backslashes escaped, control characters left out): 0 once it
does not fit */
static int json_add(char *json, int size, int *length, const char *text, int escaped)
{
	for (; *text; text++)
	{
		unsigned char character = (unsigned char)*text;

		if (escaped && character < 0x20)
			continue;
		if (escaped && (character == '"' || character == '\\'))
		{
			if (*length >= size - 1)
				return 0;
			json[(*length)++] = '\\';
		}
		if (*length >= size - 1)
			return 0;
		json[(*length)++] = (char)character;
	}
	json[*length] = 0;
	return 1;
}

/* the characters of UTF-8 text that json_add keeps */
static int text_characters(const char *text)
{
	int count = 0;

	for (; *text; text++)
		count += (unsigned char)*text >= 0x20 && ((unsigned char)*text & 0xC0) != 0x80;
	return count;
}

/* a field "name":"text", and its comma; none for text Discord refuses */
static int json_add_text(char *json, int size, int *length, const char *name, const char *text)
{
	if (text_characters(text) < 2)
		return 1;
	return json_add(json, size, length, "\"", 0) && json_add(json, size, length, name, 0) &&
		json_add(json, size, length, "\":\"", 0) && json_add(json, size, length, text, 1) &&
		json_add(json, size, length, "\",", 0);
}

int p2p_discord_activity_json(char *json, int size, unsigned long nonce, unsigned long process_id,
	const struct p2p_discord_activity *activity)
{
	char field[128];
	int length = 0;
	int fits;

	snprintf(field, sizeof(field), "{\"cmd\":\"SET_ACTIVITY\",\"nonce\":\"%lu\",\"args\":{\"pid\":%lu,\"activity\":{",
		nonce, process_id);
	fits = size > 0 && json_add(json, size, &length, field, 0) &&
		json_add_text(json, size, &length, "details", activity->details) &&
		json_add_text(json, size, &length, "state", activity->state);
	if (fits && activity->timer_time)
	{
		snprintf(field, sizeof(field), "\"timestamps\":{\"%s\":%llu},", activity->counting_down ? "end" : "start",
			activity->timer_time);
		fits = json_add(json, size, &length, field, 0);
	}
	/* (the image uploaded as "logo" under the application's Rich Presence
	art assets) */
	fits = fits && json_add(json, size, &length,
		"\"assets\":{\"large_image\":\"logo\",\"large_text\":\"Halo: Combat Evolved\"},", 0);
	if (fits && activity->party[0] && activity->player_count >= 1 && activity->player_count <= activity->maximum_player_count)
	{
		snprintf(field, sizeof(field), "\"party\":{\"id\":\"%s\",\"size\":[%d,%d]},", activity->party,
			activity->player_count, activity->maximum_player_count);
		fits = json_add(json, size, &length, field, 0);
		if (fits && activity->secret[0])
		{
			fits = json_add(json, size, &length, "\"secrets\":{\"join\":\"", 0) &&
				json_add(json, size, &length, activity->secret, 1) && json_add(json, size, &length, "\"},", 0);
		}
	}
	fits = fits && json_add(json, size, &length, "\"instance\":false}}}", 0);
	return fits ? length : 0;
}

static int send_activity(void)
{
	struct p2p_discord_activity activity = discord.presence;
	char json[2048];
	int size;
	int show_server = config_boolean("discord.show_server") != 0;

	/* The game samples its lines once a second. Keep the send pending until
	it has sampled them with the current privacy setting. */
	if (show_server != discord.presence_shows_server)
		return 0;
	activity.secret[0] = 0;
	/* (with the server hidden, discord.show_server, no invite: its party
	would show the game's players) */
	if (discord.hosting && show_server)
	{
		snprintf(activity.secret, sizeof(activity.secret), "%s", discord.secret);
		/* (an invite needs a party: the tunnel's count until the game says) */
		if (activity.maximum_player_count <= 0)
		{
			activity.player_count = discord.player_count;
			activity.maximum_player_count = discord.maximum_player_count;
		}
	}
	size = p2p_discord_activity_json(json, sizeof(json), ++discord.nonce, (unsigned long)posix_process_id(),
		&activity);
	if (size > 0)
	{
		if (show_server)
			discord.output_has_visible_activity = 1;
		discord_send(_opcode_frame, json, size);
	}
	return 1;
}

/* a string field's value in json, without its escapes' backslashes */
static int json_string(const char *json, const char *name, char *value, int size)
{
	char pattern[64];
	const char *start;
	int length = 0;

	snprintf(pattern, sizeof(pattern), "\"%s\"", name);
	start = strstr(json, pattern);
	if (!start)
		return 0;
	start += strlen(pattern);
	while (*start == ' ' || *start == ':')
		start++;
	if (*start++ != '"')
		return 0;
	while (*start && *start != '"' && length < size - 1)
	{
		if (*start == '\\' && start[1])
			start++;
		value[length++] = *start++;
	}
	value[length] = 0;
	return 1;
}

static void frame_received(int opcode, char *json)
{
	char event[64];

	switch (opcode)
	{
	case _opcode_frame:
		if (!json_string(json, "evt", event, sizeof(event)))
			break;
		if (!strcmp(event, "READY"))
		{
			char command[256];
			int size;

			discord.ready = 1;
			platform_log("Internet play: connected to Discord");
			/* (who is signed in: its user, after the configuration) */
			{
				const char *user = strstr(json, "\"user\"");
				char value[128];

				discord.user_id[0] = 0;
				discord.user_name[0] = 0;
				if (user && json_string(user, "id", value, sizeof(value)))
					p2p_discord_sanitize(discord.user_id, sizeof(discord.user_id), value, 0);
				if (user && json_string(user, "username", value, sizeof(value)))
					p2p_discord_sanitize(discord.user_name, sizeof(discord.user_name), value, 1);
			}
			size = snprintf(command, sizeof(command),
				"{\"cmd\":\"SUBSCRIBE\",\"evt\":\"ACTIVITY_JOIN\",\"nonce\":\"%lu\"}", ++discord.nonce);
			discord_send(_opcode_frame, command, size);
			discord.changed = 1;
		}
		else if (!strcmp(event, "ACTIVITY_JOIN"))
		{
			char secret[P2P_DISCORD_SECRET_SIZE];

			if (json_string(json, "secret", secret, sizeof(secret)))
			{
				platform_log("Internet play: accepted a Discord invite");
				p2p_invite_received(secret);
			}
		}
		else if (!strcmp(event, "ERROR"))
		{
			char message[256];

			if (json_string(json, "message", message, sizeof(message)))
				platform_log("Internet play: Discord: %s", message);
		}
		break;
	case _opcode_close:
		discord_close();
		break;
	case _opcode_ping:
		discord_send(_opcode_pong, json, (int)strlen(json));
		break;
	}
}

static void discord_read(void)
{
	for (;;)
	{
		int size = posix_discord_read(discord.handle, discord.input + discord.input_size,
			BUFFER_SIZE - 1 - discord.input_size);

		if (size < 0)
		{
			if (discord.ready)
				platform_log("Internet play: disconnected from Discord");
			discord_close();
			return;
		}
		if (size == 0)
			break;
		discord.input_size += size;
		if (discord.input_size >= BUFFER_SIZE - 1)
			break;
	}
	while (discord.input_size >= 8)
	{
		int opcode = discord.input[0] | discord.input[1] << 8;
		int length = discord.input[4] | discord.input[5] << 8 | discord.input[6] << 16;
		char json[BUFFER_SIZE];

		if (length > BUFFER_SIZE - 9)
		{
			discord_close();
			return;
		}
		if (discord.input_size < 8 + length)
			break;
		memcpy(json, discord.input + 8, (size_t)length);
		json[length] = 0;
		memmove(discord.input, discord.input + 8 + length, (size_t)(discord.input_size - 8 - length));
		discord.input_size -= 8 + length;
		frame_received(opcode, json);
		if (discord.handle < 0)
			return;
	}
}

void p2p_discord_update(void)
{
	if (!discord.checked)
	{
		const char *application = config_string("discord.application_id");

		discord.checked = 1;
		/* (an application's id is digits: it goes into a file's path and
		the handshake's JSON) */
		if (*application && strlen(application) < sizeof(discord.application) &&
			strspn(application, "0123456789") == strlen(application))
		{
			char scheme[48];

			strcpy(discord.application, application);
			discord.enabled = 1;
			/* how Discord starts the game for an invite when it is not
			running; the game then receives the invite once connected */
			snprintf(scheme, sizeof(scheme), "discord-%s", application);
			/* (it lets go of the p2p lock while it may wait) */
			p2p_register_url_scheme(scheme, "Halo: Combat Evolved");
		}
	}
	if (!discord.enabled)
		return;
	if (discord.handle < 0)
	{
		char handshake[128];
		int size;

		/* (unsigned, as the clock wraps) */
		if (discord.attempted && (unsigned int)(p2p_now() - discord.attempt_time) < (unsigned int)RETRY_INTERVAL)
			return;
		discord.attempted = 1;
		discord.attempt_time = p2p_now();
		discord.handle = posix_discord_connect();
		if (discord.handle < 0)
			return;
		size = snprintf(handshake, sizeof(handshake), "{\"v\":1,\"client_id\":\"%s\"}", discord.application);
		discord_send(_opcode_handshake, handshake, size);
		if (discord.handle < 0)
			return;
	}
	discord_flush();
	if (discord.handle < 0)
		return;
	discord_read();
	if (discord.ready && discord.changed &&
		(!discord.sent || (unsigned int)(p2p_now() - discord.sent_time) >= (unsigned int)ACTIVITY_INTERVAL) &&
		send_activity())
	{
		discord.changed = 0;
		discord.sent = 1;
		discord.sent_time = p2p_now();
	}
}

void p2p_discord_set_hosting(const char *secret, int player_count, int maximum_player_count)
{
	discord.hosting = secret != NULL;
	if (secret)
		snprintf(discord.secret, sizeof(discord.secret), "%s", secret);
	discord.player_count = player_count;
	discord.maximum_player_count = maximum_player_count;
	discord.changed = 1;
}

/* XNet registers the host's public key identifier on every machine.
Only send_activity attaches an invite, and only on the host. */
void p2p_discord_set_session(const struct XNKID *id)
{
	_Static_assert(sizeof(id->ab) == P2P_DISCORD_SESSION_ID_SIZE, "Discord party ID must fit the XNet session ID");
	pthread_mutex_lock(&p2p_lock);
	if (id)
		p2p_hex(id->ab, sizeof(id->ab), discord.presence.party);
	else
		discord.presence.party[0] = 0;
	discord.changed = 1;
	pthread_mutex_unlock(&p2p_lock);
}

void p2p_discord_set_presence(const char *details, const char *state, int show_server, int player_count,
	int maximum_player_count, long timer_seconds, int counting_down, unsigned long long now)
{
	struct p2p_discord_activity *presence = &discord.presence;
	unsigned long long timer_time = 0;
	unsigned long long moved;

	if (timer_seconds >= 0)
		timer_time = counting_down ? now + (unsigned long long)timer_seconds : now - (unsigned long long)timer_seconds;
	moved = timer_time > presence->timer_time ? timer_time - presence->timer_time : presence->timer_time - timer_time;
	if (discord.presence_shows_server == show_server &&
		!strcmp(presence->details, details) && !strcmp(presence->state, state) &&
		presence->player_count == player_count && presence->maximum_player_count == maximum_player_count &&
		presence->counting_down == counting_down && moved <= TIMER_SLACK_SECONDS)
	{
		return;
	}
	discord.presence_shows_server = show_server;
	snprintf(presence->details, sizeof(presence->details), "%s", details);
	snprintf(presence->state, sizeof(presence->state), "%s", state);
	presence->player_count = player_count;
	presence->maximum_player_count = maximum_player_count;
	presence->counting_down = counting_down;
	presence->timer_time = timer_time;
	discord.changed = 1;
}
