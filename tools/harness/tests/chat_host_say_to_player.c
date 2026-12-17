/*
CHAT_HOST_SAY_TO_PLAYER.C (test)

The real network_chat_host_say_to_player (port/linux/game/network_chat.c):
the host's notice to one player alone (Headhunter's skulls carried). A
player on a client machine is sent it as the host's replies to that machine
are (chat_host_notice of the machine); the host's own player sees it among
the host's own lines (chat_add_notice); a bot, on the host but none of its
local players, is told nothing, nor is anyone told by a client. Players here:
0 on client machine 2, 1 the host's own, 2 a bot.
test_chat_host_say_to_player.py takes the code (under_test.inc).
*/

#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { _game_connection_local, _game_connection_network_client, _game_connection_network_server };

struct player_datum { short local_player_index; };

static struct player_datum players[3] = { { NONE }, { 0 }, { NONE } };
static long machines[3] = { 2, NONE, NONE };
static int connection;
/* what was said: to which machine (NONE for every one), and shown here */
static long noticed_machine;
static int notices;
static int shown_here;

static int game_connection(void){return connection;}
/* (no player's index out of range is looked up: NONE's included) */
static long distributed_player_machine(short player_index)
{CHECK(player_index>=0&&player_index<3,"a player's machine: %d",player_index);return machines[player_index];}
static struct player_datum *player_get(long player_index)
{
 long index=DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
 CHECK(player_index!=NONE&&index<3,"a player: %ld",player_index);
 return &players[index];
}
static void chat_host_notice(long machine_index,char const *text){(void)text;noticed_machine=machine_index;notices++;}
static void chat_add_notice(char const *text){(void)text;shown_here++;}

#include "under_test.inc"

static void reset(int game_connection_kind)
{
 connection=game_connection_kind;
 noticed_machine=-2;
 notices=0;
 shown_here=0;
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 CASE("client") {
  reset(_game_connection_network_server);
  network_chat_host_say_to_player(0x12340000,"You have 3 skulls");
  CHECK(notices==1&&noticed_machine==2,"to the player's machine alone: %d to %ld",notices,noticed_machine);
  CHECK(!shown_here,"and not here");
 } else CASE("host_player") {
  reset(_game_connection_network_server);
  network_chat_host_say_to_player(0x12340001,"You have 3 skulls");
  CHECK(shown_here==1,"the host's own player sees it here");
  CHECK(!notices,"and no machine is sent it: %d to %ld",notices,noticed_machine);
 } else CASE("bot") {
  reset(_game_connection_network_server);
  network_chat_host_say_to_player(0x12340002,"You have 3 skulls");
  CHECK(!notices&&!shown_here,"a bot is told nothing");
 } else CASE("not_host") {
  reset(_game_connection_network_client);
  network_chat_host_say_to_player(0x12340000,"You have 3 skulls");
  CHECK(!notices&&!shown_here,"a client tells no one");
  reset(_game_connection_network_server);
  network_chat_host_say_to_player(NONE,"You have 3 skulls");
  CHECK(!notices&&!shown_here,"nor the host no player");
 } else {
  fprintf(stderr,"unknown case %s\n",case_name);
  return 2;
 }
 return 0;
}
