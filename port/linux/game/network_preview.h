/*
NETWORK_PREVIEW.H

The pre-join roster belongs to the browser. Its machine indices are
row numbers, never indices into the client's connections.
*/

#ifndef NETWORK_PREVIEW_H
#define NETWORK_PREVIEW_H

struct network_preview
{
	struct network_game game;
	short first, count, red, percent, multiplier, host;
	short ping[8];
	boolean speaking[8];
};

struct network_preview_target
{
	unsigned long address;
	byte nonce[8];
	struct network_game_map map;
	wchar_t name[16];
	short engine, maximum, score;
	byte teams, kind;
};

struct network_game_client;
struct network_game_server;
struct transport_address;

enum network_game_message_type_preview
{
	_message_client_preview = 126,
	_message_server_preview = 127
};

struct network_preview *network_preview_update(void const *advertisement, short first);
void network_preview_reset(void);
boolean network_game_client_preview_target(struct network_game_client *client, void const *game,
	struct network_preview_target *target);
void network_preview_respond(struct network_game_server *server, struct transport_address *source,
	void const *message, short size);
void network_preview_receive(struct network_game_client *client, struct transport_address *source,
	void const *message, short size);

#endif
