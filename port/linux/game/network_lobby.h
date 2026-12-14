/*
NETWORK_LOBBY.H

The lobby's machine round trips and the host's co-op settings.
*/

#ifndef __NETWORK_LOBBY_H
#define __NETWORK_LOBBY_H

/* milliseconds, NONE until measured */
long network_lobby_ping(short machine_index);
/* FALSE when the host has not told us. Both zero for no extra enemies. */
boolean network_lobby_enemies(short *percent, short *multiplier);

void network_lobby_reset(void);
void network_lobby_host_update(boolean cooperative);
boolean network_lobby_handles_message(word const *message, word size);
void network_lobby_handle_message(long machine_index, word const *message, word size);

#endif /* __NETWORK_LOBBY_H */
