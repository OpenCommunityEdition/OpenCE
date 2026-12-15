/*
NETWORK_PREVIEW.C (test)

A searching client, its selected advertisement and a host playing a game.
*/

#include "harness.h"
#include "../../../port/linux/include/halo_port_limits.h"
#define wchar_t unsigned short
typedef unsigned short word;
#define NUMBEROF(x) (sizeof(x) / sizeof((x)[0]))
#define PIN(v,a,b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#define csmemset memset
#define csmemcpy memcpy
#define MAXIMUM_NETWORK_ADVERTISED_GAMES 1
#define GAME_MODES_KIND_HARDCORE 128
#define IPV4_ADDRESS_LENGTH 4
#define NETWORK_GAME_SERVER_PORT 5150
#define NETWORK_GAME_CLIENT_PORT 5151
#define _network_game_client_state_searching 1
#define _friendly_fire_explosives_only 3
#define game_engine_race 5

struct network_game_map { long version; char name[128]; };
struct network_player { wchar_t name[12]; short machine_index, controller_index, team_index; };
struct network_game
{
	wchar_t name[16];
	struct network_game_map map;
	short maximum_players, player_count, difficulty;
	struct { short game_engine_index; struct { short teams, score_to_win; } universal_variant; } variant;
	struct { short mode, hardcore, time_limit, friendly_fire; } variant_options;
	struct network_player players[128];
};
struct network_advertised_game
{
	byte nonce[8];
	wchar_t game_name[16];
	struct network_game_map map;
	short engine_type, maximum_player_count, unknown100, has_teams;
};
struct network_game_client
{
	boolean connection;
	short state;
	struct network_advertised_game available_games[1];
};
struct network_game_server { struct network_game game; };
struct transport_address { struct { unsigned long long_words[1]; } address; word address_length, port; };
#include "../../../port/linux/game/network_preview.h"

static struct { byte flags, kind; unsigned long address; } network_game_client_advertised_versions[1];
static struct network_game_client client;
static struct network_game_server host;
static struct transport_address from_client = { {{7}}, 4, NETWORK_GAME_CLIENT_PORT };
static struct transport_address from_server = { {{5}}, 4, NETWORK_GAME_SERVER_PORT };
static unsigned long now;
static word packet[127];
static short writes, sequence;
static unsigned long system_milliseconds(void) { return now; }
static struct network_game_client *global_network_game_client_get(void) { return &client; }
#define network_game_client_advertised_game_is_valid(g) TRUE
#define network_game_server_get_game(s) (&(s)->game)
#define network_game_server_get_connection(s) TRUE
#define network_game_client_get_connection(c) FALSE
#define network_game_client_get_local_machine_index() 0
#define network_player_is_valid(p) ((p)->machine_index >= 0)
#define distributed_machine_measured_ping(m) (m + 20)
#define network_voice_machine_speaking(m) ((m) == 2)
#define network_lobby_enemies(p,m) (*(p) = 125, *(m) = 0)
#define transport_is_nonce(n,s) (!memcmp(n, client.available_games->nonce, s))
#define build_message_header(h,s,t,f) (*(h) = (s))
#define XNetRandom(d,s) (memset(d, ++sequence, s), 0)

static boolean network_connection_write(boolean server, void *data, word size,
	struct transport_address *target, boolean reliable)
{
	CHECK(size == sizeof(packet) && !reliable, "one fixed datagram");
	CHECK(target->port == (server ? NETWORK_GAME_CLIENT_PORT : NETWORK_GAME_SERVER_PORT), "wrong port");
	memcpy(packet, data, size);
	writes++;
	return TRUE;
}

#include "preview.inc"

static void respond(void)
{
	network_preview_respond(&host, &from_client, packet, sizeof(packet));
}

static void receive(void)
{
	network_preview_receive(&client, &from_server, packet, sizeof(packet));
}

int main(int argc, char **argv)
{
	struct network_advertised_game *ad = client.available_games;
	struct network_preview *page;
	struct preview_packet bad;
	short i;
	char const *test = argv[1];

	client.connection = TRUE;
	client.state = _network_game_client_state_searching;
	ad->maximum_player_count = 128;
	ad->engine_type = host.game.variant.game_engine_index = 2;
	ad->has_teams = host.game.variant.universal_variant.teams = TRUE;
	ad->unknown100 = 50;
	ad->nonce[0] = 19;
	network_game_client_advertised_versions->address = 5;
	network_game_client_advertised_versions->flags = HALO_PORT_ADVERTISED_IN_PROGRESS_FLAG;
	if (!strcmp(test, "legacy"))
	{
		CHECK(!network_preview_update(ad, 0, 0) && !writes, "44 host was queried");
		network_game_client_advertised_versions->flags |= HALO_PORT_ADVERTISED_CAPABILITIES_FLAG;
		CHECK(!network_preview_update(ad, 0, 0) && !writes, "45 host was queried");
		return 0;
	}
	network_game_client_advertised_versions->flags |= HALO_PORT_ADVERTISED_CAPABILITIES_FLAG |
		HALO_PORT_ADVERTISED_PREVIEW_FLAG;
	for (i = 0; i < 128; i++)
	{
		host.game.players[i].name[0] = 'A' + i % 26;
		host.game.players[i].machine_index = i;
		host.game.players[i].team_index = i % 2;
	}
	if (!strcmp(test, "columns"))
		host.game.players[0].team_index = 1;
	if (!strcmp(test, "paging"))
		ad->has_teams = host.game.variant.universal_variant.teams = FALSE;
	if (!strcmp(test, "campaign"))
	{
		ad->engine_type = host.game.variant.game_engine_index = 0;
		host.game.difficulty = 3;
		host.game.variant_options.friendly_fire = 1;
	}
	CHECK(!network_preview_update(ad, 0, 0) && writes == 1, "first request");
	if (!strcmp(test, "malformed"))
	{
		memcpy(&bad, packet, sizeof(bad));
		network_preview_respond(&host, &from_client, &bad, sizeof(bad) - 1);
		network_preview_respond(&host, &from_server, &bad, sizeof(bad));
		bad.nonce[0]++;
		network_preview_respond(&host, &from_client, &bad, sizeof(bad));
		bad.nonce[0]--;
		bad.first = 3;
		network_preview_respond(&host, &from_client, &bad, sizeof(bad));
		CHECK(writes == 1, "host answered invalid request");
	}
	memcpy(&bad, packet, sizeof(bad));
	respond();
	network_preview_respond(&host, &from_client, &bad, sizeof(bad));
	CHECK(writes == 2, "host did not answer exactly once");
	if (!strcmp(test, "malformed"))
	{
		memcpy(&bad, packet, sizeof(bad));
		network_preview_receive(&client, &from_server, packet, sizeof(packet) - 1);
		network_preview_receive(&client, &from_client, packet, sizeof(packet));
		bad.challenge[0]++;
		network_preview_receive(&client, &from_server, &bad, sizeof(bad));
		bad.challenge[0]--;
		bad.total = 129;
		network_preview_receive(&client, &from_server, &bad, sizeof(bad));
		bad.total = 128;
		bad.rows[0].blue = 1;
		network_preview_receive(&client, &from_server, &bad, sizeof(bad));
		bad.rows[0].blue = 0;
		bad.rows[0].name[11] = 'x';
		network_preview_receive(&client, &from_server, &bad, sizeof(bad));
		CHECK(!network_preview_update(ad, 0, 0) && writes == 2, "accepted invalid reply");
	}
	receive();
	page = network_preview_update(ad, 0, 0);
	CHECK(page && page->loaded[0] && page->game.player_count == 128, "bad first page");
	if (!strcmp(test, "columns"))
	{
		CHECK(page->red == 63, "uneven teams");
		for (i = 0; i < 2; i++)
		{
			now += 250;
			network_preview_update(ad, 0, 8);
			respond();
			receive();
		}
		CHECK(page->game.players[0].name[0] == 'C', "red column replaced");
		CHECK(page->game.players[71].name[0] == 'P' && page->game.players[78].name[0] == 'D',
			"blue column straddles two pages");
		host.game.players[0].team_index = 0;
		now += 1100;
		network_preview_update(ad, 0, 8);
		respond();
		receive();
		CHECK(page->red == 64 && !page->loaded[8] && !page->game.players[71].name[0], "stale indices after team change");
		network_game_client_advertised_versions->flags = HALO_PORT_ADVERTISED_IN_PROGRESS_FLAG;
		CHECK(!network_preview_update(ad, 0, 0) && !page->loaded[0], "cached roster on legacy fallback");
	}
	if (!strcmp(test, "teams"))
	{
		CHECK(page->red == 64 && page->host == 0 && page->ping[0] == 0, "host or teams");
		CHECK(page->game.players[1].name[0] == 'C' && page->speaking[1] && page->ping[1] == 22, "row order");
		CHECK(page->game.variant.universal_variant.score_to_win == 50, "score");
	}
	if (!strcmp(test, "campaign"))
		CHECK(page->percent == 125 && page->game.difficulty == 3 && page->game.variant_options.friendly_fire == 1,
			"missing campaign settings");
	if (!strcmp(test, "expired"))
	{
		now = 3001;
		CHECK(!network_preview_update(ad, 0, 0), "stale data");
		respond();
		ad->nonce[0]++;
		CHECK(!network_preview_update(ad, 0, 0), "new host");
		receive();
		CHECK(!network_preview_update(ad, 0, 0), "reply for previous game");
	}
	if (!strcmp(test, "paging"))
	{
		now = 250;
		network_preview_update(ad, 120, 0);
		respond();
		receive();
		page = network_preview_update(ad, 120, 0);
		CHECK(page && page->loaded[15] && page->host == 0 &&
			page->game.players[127].name[0] == 'A' + 127 % 26, "last page");
		for (i = 8; i < 128; i++)
			host.game.players[i].machine_index = NONE;
		now += 1000;
		network_preview_update(ad, 120, 0);
		respond();
		receive();
		now += 250;
		network_preview_update(ad, 120, 0);
		respond();
		receive();
		page = network_preview_update(ad, 120, 0);
		CHECK(page && page->loaded[0] && !page->loaded[15] && page->game.player_count == 8, "lost final page");
	}
	return 0;
}
