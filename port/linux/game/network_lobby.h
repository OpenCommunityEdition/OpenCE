/*
NETWORK_LOBBY.H

The lobby's machine round trips and the host's co-op settings.
*/

#ifndef __NETWORK_LOBBY_H
#define __NETWORK_LOBBY_H

/* the map family the host loads, before its name is shortened for display */
int network_lobby_map_format(char const *level);

struct p2p_local_game;
struct p2p_listing;
boolean network_lobby_listing(short index, struct p2p_local_game *local, struct p2p_listing *listing);

/* milliseconds, NONE until measured */
long network_lobby_ping(short machine_index);
/* false until the host reports its settings, both zero for no extra enemies */
boolean network_lobby_enemies(short *percent, short *multiplier);

void network_lobby_reset(void);
void network_lobby_host_update(boolean cooperative);
boolean network_lobby_handles_message(word const *message, word size);
void network_lobby_handle_message(long machine_index, word const *message, word size);

#endif /* __NETWORK_LOBBY_H */
