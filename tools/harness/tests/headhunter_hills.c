/*
HEADHUNTER_HILLS.C (test)

King of the Hill's hills in Headhunter (source/game/game_engine_king.c,
port/linux/game/headhunter.c): the real king_calculate_hill_state, whose
announcer says "hill controlled" after a player holds a hill and "hill
contested" when another steps in, says neither in Headhunter, where the hill
takes skulls and its time scores nothing; the real king_hills_changed tells
whether the hills in play moved to others; the real headhunter_hills_moved
says "Destination moved!" in the chat, a host's Headhunter alone.
test_headhunter_hills.py takes the code (world.inc, under_test.inc).
*/

#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TICKS_PER_SECOND 30
#define TICKS_PER_MINUTE (60*TICKS_PER_SECOND)
#define HALO_PORT_MAXIMUM_NETWORK_PLAYERS 16
#define DATUM_INDEX_NEW(absolute, identifier) (((long)(identifier) << 16) | (absolute))

typedef struct { real x, y; } real_point2d;
struct player_datum { short team_index; };
struct data_iterator { long index; long datum_index; };

#include "world.inc"

enum { _game_mode_none, _game_mode_headhunter = 4 };

static struct player_datum players[2];
static long player_count;
static void *player_data = players;
static struct { boolean on_the_hill[HALO_PORT_MAXIMUM_NETWORK_PLAYERS]; } king_globals;
static struct king_hill king_hills[MAXIMUM_HILLS_AT_ONCE];
static short king_hill_count;
static boolean teams;
static short mode;
static boolean distributed_client;
static long sounds[64];
static int sound_count;
static char said[4][64];
static int said_count;

static void data_iterator_new(struct data_iterator *iterator,void *data){(void)data;iterator->index=-1;}
static void *data_iterator_next(struct data_iterator *iterator)
{
 if(++iterator->index>=player_count)return NULL;
 iterator->datum_index=DATUM_INDEX_NEW(iterator->index,0x1234);
 return &players[iterator->index];
}
static boolean player_inside_this_hill(long player_index,struct king_hill const *hill)
{(void)player_index;(void)hill;return TRUE;}
static boolean game_engine_has_teams(void){return teams;}
static short game_modes_mode(void){return mode;}
static boolean network_game_distributed_client(void){return distributed_client;}
static void game_engine_play_multiplayer_sound(long sound){if(sound_count<64)sounds[sound_count++]=sound;}
static void network_chat_host_say(char const *text)
{if(said_count<4)snprintf(said[said_count++],sizeof(said[0]),"%s",text);}

#include "under_test.inc"

static void world(short game_mode,boolean team_game)
{
 memset(king_hills,0,sizeof(king_hills));
 memset(&king_globals,0,sizeof(king_globals));
 memset(players,0,sizeof(players));
 king_hill_count=1;
 king_hills[0].hill_previous_controller=NONE;
 mode=game_mode;
 teams=team_game;
 distributed_client=FALSE;
 sound_count=0;
 said_count=0;
}

static int sounds_of(long sound)
{
 int index,count=0;

 for(index=0;index<sound_count;index++)count+=sounds[index]==sound;
 return count;
}

/* a player on the hill for as long as "hill controlled" takes, then another
steps in (of the other team in a team game) */
static void hold_then_contest(void)
{
 int tick;

 player_count=2;
 players[1].team_index=1;
 king_globals.on_the_hill[0]=TRUE;
 for(tick=0;tick<=HILL_CONTROL_TIME+2;tick++)king_calculate_hill_state(&king_hills[0]);
 king_globals.on_the_hill[1]=TRUE;
 king_calculate_hill_state(&king_hills[0]);
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 CASE("king_voice") {
  world(_game_mode_none,FALSE);
  hold_then_contest();
  CHECK(sounds_of(_multiplayer_sound_hill_controlled)==1,"King says hill controlled: %d",sounds_of(_multiplayer_sound_hill_controlled));
  CHECK(sounds_of(_multiplayer_sound_hill_contested)==1,"and hill contested");
  world(_game_mode_none,TRUE);
  hold_then_contest();
  CHECK(sounds_of(_multiplayer_sound_hill_controlled)==1&&sounds_of(_multiplayer_sound_hill_contested)==1,
   "so does Team King");
 } else CASE("headhunter_quiet") {
  world(_game_mode_headhunter,FALSE);
  hold_then_contest();
  CHECK(!sound_count,"Headhunter says neither: %d sounds",sound_count);
  CHECK(king_hills[0].hill_state==king_hill_contested,"and the hill's state goes on");
  world(_game_mode_headhunter,TRUE);
  hold_then_contest();
  CHECK(!sound_count,"nor Team Headhunter: %d sounds",sound_count);
  CHECK(king_hills[0].hill_state==king_hill_contested,"its state too");
 } else CASE("changed") {
  long ids[2]={3,7};
  world(_game_mode_headhunter,FALSE);
  king_hill_count=2;king_hills[0].hill_id=7;king_hills[1].hill_id=3;
  CHECK(!king_hills_changed(ids,2),"the same two hills, in another order, did not move");
  king_hills[1].hill_id=5;
  CHECK(king_hills_changed(ids,2),"one of them elsewhere moved");
  king_hill_count=1;king_hills[1].hill_id=3;
  CHECK(king_hills_changed(ids,2),"fewer hills in play moved");
  ids[0]=7;
  CHECK(!king_hills_changed(ids,1),"one hill kept did not move");
 } else CASE("moved") {
  world(_game_mode_headhunter,FALSE);
  headhunter_hills_moved();
  CHECK(said_count==1&&!strcmp(said[0],"Destination moved!"),"%d: %s",said_count,said[0]);
  world(_game_mode_none,FALSE);
  headhunter_hills_moved();
  CHECK(!said_count,"King's hills move with no line: %s",said[0]);
  world(_game_mode_headhunter,FALSE);
  distributed_client=TRUE;
  headhunter_hills_moved();
  CHECK(!said_count,"a client says nothing (the host does)");
 } else {
  fprintf(stderr,"unknown case %s\n",case_name);
  return 2;
 }
 return 0;
}
