/*
NETWORK_PREVIEW.C

A searching client asks just the selected host for a page. The two
datagrams are the same size so that an answer is never bigger than its
request. No player, connection or slot is created by looking at a game.
*/

#include "cseries.h"
#include "cseries/cseries_windows.h"
#include "bungie_net/network/transport.h"
#include "networking/network_game_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_protocol.h"
#include "networking/network_client_manager.h"
#include "networking/network_server_manager_internal.h"
#include "network_distributed.h"
#include "network_voice.h"
#include "network_lobby.h"
#include "game_modes.h"
#include "network_preview.h"

#include <string.h>

enum
{
	PREVIEW_REFRESH = 1000,
	PREVIEW_TIMEOUT = 3000,
	PREVIEW_PAGE_DELAY = 200
};

struct preview_row
{
	wchar_t name[12];
	short ping;
	byte blue;
	byte speaking;
};

struct preview_packet
{
	word header;
	byte nonce[8];
	byte challenge[8];
	short minutes;
	struct preview_row rows[PREVIEW_ROWS];
	byte first;
	byte total;
	byte red;
	byte host; /* a row on this page, or PREVIEW_ROWS */
	byte difficulty;
	byte friendly_fire;
	byte percent;
	byte multiplier;
	byte version;
	byte type;
};

typedef char preview_packet_size[sizeof(struct preview_packet) == 254 ? 1 : -1];

static struct
{
	struct network_preview_target target;
	struct network_preview page;
	byte challenge[8];
	short first;
	unsigned long sent, received;
	unsigned long updated[HALO_PORT_MAXIMUM_NETWORK_PLAYERS / PREVIEW_ROWS];
	boolean requested, pending, ready;
} preview;

void network_preview_reset(void)
{
	csmemset(&preview, 0, sizeof(preview));
}

/* a single address cannot take every reply slot by paging repeatedly */
static boolean preview_allow(unsigned long address)
{
	static struct
	{
		unsigned long address, time;
	} replies[64];
	unsigned long now = system_milliseconds();
	short index, slot = NONE;

	for (index = 0; index < NUMBEROF(replies); index++)
	{
		if (replies[index].address && now - replies[index].time < PREVIEW_PAGE_DELAY)
		{
			if (replies[index].address == address)
				return FALSE;
		}
		else if (slot == NONE)
			slot = index;
	}
	if (slot == NONE)
		return FALSE;
	replies[slot].address = address;
	replies[slot].time = now;
	return TRUE;
}

static void preview_players(struct preview_packet *reply, struct network_game *game)
{
	boolean teams = game->variant.game_engine_index && game->variant.universal_variant.teams;
	short host = network_game_client_get_local_machine_index();
	short team, index;

	reply->host = PREVIEW_ROWS;
	for (team = 0; team <= (teams ? 1 : 0); team++)
	{
		for (index = 0; index < NUMBEROF(game->players); index++)
		{
			struct network_player *player = &game->players[index];
			short machine = player->machine_index;
			short row = reply->total - reply->first;
			struct preview_row *entry;
			short i;

			if (!network_player_is_valid(player) || (teams && (player->team_index != 0) != team))
				continue;
			reply->total++;
			if (teams && !team)
				reply->red++;
			if (row < 0 || row >= PREVIEW_ROWS)
				continue;
			entry = &reply->rows[row];
			for (i = 0; i < NUMBEROF(entry->name) - 1 && player->name[i]; i++)
				entry->name[i] = player->name[i];
			entry->blue = (byte)team;
			entry->speaking = network_voice_machine_speaking(machine);
			entry->ping = machine == host ? 0 : (short)distributed_machine_measured_ping(machine);
			if (machine == host && !player->controller_index)
				reply->host = (byte)row;
		}
	}
}

void network_preview_respond(struct network_game_server *server, struct transport_address *source,
	void const *message, short size)
{
	struct preview_packet const *request = message;
	struct preview_packet reply;
	struct network_game *game;
	short percent, multiplier;

	if (size != sizeof(reply) || source->address_length != IPV4_ADDRESS_LENGTH ||
		!source->address.long_words[0] || source->port != NETWORK_GAME_CLIENT_PORT ||
		request->type != _message_client_preview || request->version != 46 ||
		request->first >= HALO_PORT_MAXIMUM_NETWORK_PLAYERS || request->first % PREVIEW_ROWS ||
		!transport_is_nonce(request->nonce, sizeof(request->nonce)) ||
		!preview_allow(source->address.long_words[0]))
		return;

	game = network_game_server_get_game(server);
	csmemset(&reply, 0, sizeof(reply));
	build_message_header(&reply.header, sizeof(reply), _message_type_packet, 0);
	reply.type = _message_server_preview;
	reply.version = request->version;
	reply.first = request->first;
	csmemcpy(reply.nonce, request->nonce, sizeof(reply.nonce));
	csmemcpy(reply.challenge, request->challenge, sizeof(reply.challenge));
	reply.minutes = game->variant_options.time_limit;
	if (!game->variant.game_engine_index)
	{
		reply.difficulty = (byte)game->difficulty;
		reply.friendly_fire = (byte)game->variant_options.friendly_fire;
		network_lobby_enemies(&percent, &multiplier);
		reply.percent = (byte)percent;
		reply.multiplier = (byte)multiplier;
	}
	preview_players(&reply, game);
	network_connection_write(network_game_server_get_connection(server), &reply, sizeof(reply), source, FALSE);
}

static void preview_request(struct network_game_client *client, short first, unsigned long now)
{
	struct transport_address address;
	struct preview_packet request;

	csmemset(&address, 0, sizeof(address));
	address.address.long_words[0] = preview.target.address;
	address.address_length = IPV4_ADDRESS_LENGTH;
	address.port = NETWORK_GAME_SERVER_PORT;
	csmemset(&request, 0, sizeof(request));
	build_message_header(&request.header, sizeof(request), _message_type_packet, 0);
	request.version = 46;
	request.type = _message_client_preview;
	request.first = (byte)first;
	csmemcpy(request.nonce, preview.target.nonce, sizeof(request.nonce));
	preview.first = first;
	preview.sent = now;
	preview.requested = TRUE;
	preview.pending = FALSE;
	if (XNetRandom(request.challenge, sizeof(request.challenge)))
		return;
	csmemcpy(preview.challenge, request.challenge, sizeof(preview.challenge));
	preview.pending = network_connection_write(network_game_client_get_connection(client), &request,
		sizeof(request), &address, FALSE);
}

/* the host lists Red before Blue. The visible Blue column can straddle
two of its pages. Ask for missing pages first, then refresh the oldest. */
static short preview_next_page(short first, short blue_first, unsigned long now)
{
	struct network_preview *page = &preview.page;
	short total = page->game.player_count;
	short red = preview.target.engine && preview.target.teams ? page->red : total;
	short blue = red + blue_first;
	short next = NONE, row;
	unsigned long oldest = 0;

	if (!preview.ready || !total)
		return 0;
	for (row = 0; row < total; row += PREVIEW_ROWS)
	{
		short index = row / PREVIEW_ROWS;
		unsigned long age = now - preview.updated[index];

		if (age >= PREVIEW_TIMEOUT)
			page->loaded[index] = FALSE;
		if (!(row < red && row == first) &&
			!(blue < total && row < blue + PREVIEW_ROWS && row + PREVIEW_ROWS > blue))
			continue;
		if (!page->loaded[index])
			age = PREVIEW_TIMEOUT;
		if (age >= PREVIEW_REFRESH && age > oldest)
		{
			next = row;
			oldest = age;
		}
	}
	return next;
}

struct network_preview *network_preview_update(void const *advertisement, short first, short blue_first)
{
	struct network_game_client *client = global_network_game_client_get();
	struct network_preview_target target;
	unsigned long now = system_milliseconds();

	if (!network_game_client_preview_target(client, advertisement, &target))
	{
		if (preview.requested)
			network_preview_reset();
		return NULL;
	}
	if (memcmp(&target, &preview.target, sizeof(target)))
	{
		network_preview_reset();
		preview.target = target;
	}
	if (first < 0 || first >= HALO_PORT_MAXIMUM_NETWORK_PLAYERS || first % PREVIEW_ROWS ||
		first >= preview.page.game.player_count)
		first = 0;
	if (blue_first < 0 || blue_first >= HALO_PORT_MAXIMUM_NETWORK_PLAYERS || blue_first % PREVIEW_ROWS)
		blue_first = 0;
	first = preview_next_page(first, blue_first, now);
	if (first != NONE && (!preview.requested || now - preview.sent >=
		(first == preview.first ? PREVIEW_REFRESH : PREVIEW_PAGE_DELAY)))
		preview_request(client, first, now);
	return preview.ready && now - preview.received < PREVIEW_TIMEOUT ? &preview.page : NULL;
}

static boolean preview_valid(struct preview_packet const *reply, short count)
{
	boolean teams = preview.target.engine && preview.target.teams;
	short i, j;

	if (reply->total > preview.target.maximum || reply->red > reply->total || (!teams && reply->red) ||
		reply->difficulty > 3 || reply->friendly_fire > _friendly_fire_explosives_only ||
		reply->minutes < 0 || (reply->host != PREVIEW_ROWS && reply->host >= count) ||
		(reply->percent && (reply->multiplier || reply->percent < 25 || reply->percent > 200)) ||
		(reply->multiplier && (reply->multiplier < 2 || reply->multiplier > 32)))
		return FALSE;
	for (i = 0; i < count; i++)
	{
		struct preview_row const *row = &reply->rows[i];

		if (row->ping < NONE || row->blue != (teams && reply->first + i >= reply->red) ||
			row->speaking > 1 || row->name[NUMBEROF(row->name) - 1])
			return FALSE;
		for (j = 0; row->name[j]; j++)
			if (row->name[j] < L' ')
				return FALSE;
	}
	return TRUE;
}

void network_preview_receive(struct network_game_client *client, struct transport_address *source,
	void const *message, short size)
{
	struct preview_packet const *reply = message;
	struct network_preview *page = &preview.page;
	struct network_game *game = &page->game;
	unsigned long now = system_milliseconds();
	short i, count;

	if (size != sizeof(*reply) || !preview.pending || now - preview.sent >= PREVIEW_TIMEOUT ||
		client != global_network_game_client_get() || source->address_length != IPV4_ADDRESS_LENGTH ||
		source->address.long_words[0] != preview.target.address || source->port != NETWORK_GAME_SERVER_PORT ||
		reply->type != _message_server_preview || reply->version != 46 || reply->first != preview.first ||
		memcmp(reply->nonce, preview.target.nonce, sizeof(reply->nonce)) ||
		memcmp(reply->challenge, preview.challenge, sizeof(reply->challenge)))
		return;
	count = PIN((short)reply->total - reply->first, 0, PREVIEW_ROWS);
	if (!preview_valid(reply, count))
		return;
	preview.pending = FALSE;
	/* (the last page disappeared while its request was in flight) */
	if (reply->first && !count)
	{
		preview.ready = FALSE;
		preview.first = NONE;
		return;
	}
	if (!preview.ready || game->player_count != reply->total || page->red != reply->red)
	{
		csmemset(page, 0, sizeof(*page));
		page->host = NONE;
	}
	page->loaded[reply->first / PREVIEW_ROWS] = TRUE;
	preview.updated[reply->first / PREVIEW_ROWS] = now;
	page->red = reply->red;
	if (reply->host < PREVIEW_ROWS)
		page->host = reply->first + reply->host;
	else if (page->host >= reply->first && page->host < reply->first + count)
		page->host = NONE;
	page->percent = reply->percent;
	page->multiplier = reply->multiplier;
	game->map = preview.target.map;
	csmemcpy(game->name, preview.target.name, sizeof(game->name));
	game->maximum_players = (byte)preview.target.maximum;
	game->player_count = reply->total;
	game->difficulty = reply->difficulty;
	game->variant.game_engine_index = preview.target.engine;
	game->variant.universal_variant.teams = preview.target.teams;
	game->variant.universal_variant.score_to_win = preview.target.score;
	game->variant_options.mode = preview.target.kind & ~GAME_MODES_KIND_HARDCORE;
	game->variant_options.hardcore = (preview.target.kind & GAME_MODES_KIND_HARDCORE) != 0;
	game->variant_options.time_limit = reply->minutes;
	game->variant_options.friendly_fire = reply->friendly_fire;
	for (i = 0; i < count; i++)
	{
		short row = reply->first + i;
		struct network_player *player = &game->players[row];

		csmemcpy(player->name, reply->rows[i].name, sizeof(player->name));
		player->machine_index = (char)row;
		player->team_index = reply->rows[i].blue;
		page->ping[row] = reply->rows[i].ping;
		page->speaking[row] = reply->rows[i].speaking;
	}
	preview.ready = TRUE;
	preview.received = now;
}
